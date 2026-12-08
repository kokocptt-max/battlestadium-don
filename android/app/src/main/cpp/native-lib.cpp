#include "don_android_input.h"

#include <jni.h>
#include <android/log.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <dlfcn.h>
#include <string>
#include <unistd.h>

namespace {
constexpr char kLogTag[] = "DON-Android";
constexpr int kFaceButtonMask = 0x0f;
std::atomic<bool> g_active{false};
std::atomic<float> g_axis_x{0.0f};
std::atomic<float> g_axis_y{0.0f};
std::atomic<int> g_buttons{0};

float ClampAxis(float value) {
    if (!std::isfinite(value))
        return 0.0f;
    return std::clamp(value, -1.0f, 1.0f);
}
void ClearInput() {
    g_axis_x.store(0.0f, std::memory_order_relaxed);
    g_axis_y.store(0.0f, std::memory_order_relaxed);
    g_buttons.store(0, std::memory_order_relaxed);
}

bool ReadAt(int fd, void* buffer, size_t size, off_t offset) {
    auto* out = static_cast<unsigned char*>(buffer);
    size_t done = 0;
    while (done < size) {
        const ssize_t count = pread(fd, out + done, size - done,
                                    offset + static_cast<off_t>(done));
        if (count <= 0)
            return false;
        done += static_cast<size_t>(count);
    }
    return true;
}

uint32_t ReadLe32(const unsigned char* p) {
    return static_cast<uint32_t>(p[0]) |
           (static_cast<uint32_t>(p[1]) << 8U) |
           (static_cast<uint32_t>(p[2]) << 16U) |
           (static_cast<uint32_t>(p[3]) << 24U);
}

std::string NormalizeIsoName(std::string name) {
    const size_t version = name.find(';');
    if (version != std::string::npos)
        name.resize(version);
    std::transform(name.begin(), name.end(), name.begin(),
                   [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    return name;
}

struct IsoEntry {
    uint32_t extent = 0;
    uint32_t size = 0;
    bool directory = false;
};

bool FindRootEntry(int fd, uint32_t root_extent, uint32_t root_size,
                   const std::string& wanted, IsoEntry* found) {
    constexpr size_t kSector = 2048;
    std::array<unsigned char, kSector> sector{};
    uint32_t consumed = 0;
    while (consumed < root_size) {
        const size_t chunk = std::min<size_t>(kSector, root_size - consumed);
        if (!ReadAt(fd, sector.data(), chunk,
                    static_cast<off_t>(root_extent) * kSector + consumed))
            return false;
        size_t pos = 0;
        while (pos < chunk) {
            const unsigned int record_length = sector[pos];
            if (record_length == 0)
                break; // Remaining bytes in this sector are padding.
            if (record_length < 34 || pos + record_length > chunk)
                return false;
            const unsigned int name_length = sector[pos + 32];
            if (33U + name_length > record_length)
                return false;
            std::string name(reinterpret_cast<const char*>(sector.data() + pos + 33),
                             name_length);
            if (name != std::string(1, '\0') && name != std::string(1, '\1') &&
                NormalizeIsoName(name) == wanted) {
                if (found != nullptr) {
                    found->extent = ReadLe32(sector.data() + pos + 2);
                    found->size = ReadLe32(sector.data() + pos + 10);
                    found->directory = (sector[pos + 25] & 0x02U) != 0;
                }
                return true;
            }
            pos += record_length;
        }
        consumed += static_cast<uint32_t>(chunk);
    }
    return false;
}

std::string InspectPs2Iso(int fd) {
    constexpr size_t kSector = 2048;
    std::array<unsigned char, kSector> pvd{};
    if (!ReadAt(fd, pvd.data(), pvd.size(), static_cast<off_t>(16 * kSector)))
        return "ISO tidak dapat dibaca secara acak. Coba file ISO lokal yang mendukung seek.";
    if (pvd[0] != 1 || std::memcmp(pvd.data() + 1, "CD001", 5) != 0 || pvd[6] != 1)
        return "Format ISO9660 tidak valid atau bukan disc PS2 yang dikenali.";

    const uint32_t root_extent = ReadLe32(pvd.data() + 158);
    const uint32_t root_size = ReadLe32(pvd.data() + 166);
    if (root_extent == 0 || root_size == 0 || root_size > 16U * 1024U * 1024U)
        return "Struktur direktori ISO tidak valid.";

    IsoEntry system_cnf{};
    if (!FindRootEntry(fd, root_extent, root_size, "SYSTEM.CNF", &system_cnf) ||
        system_cnf.directory || system_cnf.size == 0 || system_cnf.size > 4096)
        return "ISO9660 terbaca, tetapi SYSTEM.CNF tidak ditemukan di direktori utama.";

    std::array<char, 4097> config{};
    if (!ReadAt(fd, config.data(), system_cnf.size,
                static_cast<off_t>(system_cnf.extent) * kSector))
        return "SYSTEM.CNF ditemukan, tetapi isinya gagal dibaca.";
    const std::string text(config.data(), system_cnf.size);
    std::string boot_name;
    size_t line_start = 0;
    while (line_start < text.size()) {
        const size_t line_end = text.find_first_of("\r\n", line_start);
        const std::string line = text.substr(line_start,
            line_end == std::string::npos ? std::string::npos : line_end - line_start);
        const size_t equals = line.find('=');
        if (equals != std::string::npos) {
            std::string key = line.substr(0, equals);
            key.erase(std::remove_if(key.begin(), key.end(),
                [](unsigned char c) { return std::isspace(c) != 0; }), key.end());
            std::transform(key.begin(), key.end(), key.begin(),
                [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
            if (key == "BOOT2") {
                std::string value = line.substr(equals + 1);
                const size_t slash = value.find_last_of("\\/");
                boot_name = value.substr(slash == std::string::npos ? 0 : slash + 1);
                boot_name.erase(std::remove_if(boot_name.begin(), boot_name.end(),
                    [](unsigned char c) { return std::isspace(c) != 0; }), boot_name.end());
                boot_name = NormalizeIsoName(boot_name);
                break;
            }
        }
        if (line_end == std::string::npos) break;
        line_start = line_end + 1;
    }
    if (boot_name.empty())
        return "SYSTEM.CNF ditemukan, tetapi entri BOOT2 tidak ada.";

    IsoEntry boot_elf{};
    if (!FindRootEntry(fd, root_extent, root_size, boot_name, &boot_elf) ||
        boot_elf.directory || boot_elf.size == 0)
        return "BOOT2 menunjuk ke " + boot_name + ", tetapi file boot tidak ditemukan di root ISO.";

    const std::string volume(reinterpret_cast<const char*>(pvd.data() + 40), 32);
    const size_t end = volume.find_last_not_of(' ');
    const std::string label = end == std::string::npos ? "PS2 DISC" : volume.substr(0, end + 1);
    return "ISO9660 valid: " + label + "\nSYSTEM.CNF dan BOOT2 ditemukan: " +
           boot_name + "\nFile boot terdeteksi (" + std::to_string(boot_elf.size) +
           " byte). Runtime belum menjalankan game.";
}
}  // namespace

extern "C" int don_android_get_input(DonAndroidInputState* out_state) {
    if (out_state == nullptr)
        return 0;
    out_state->active = g_active.load(std::memory_order_acquire) ? 1 : 0;
    out_state->axis_x = g_axis_x.load(std::memory_order_relaxed);
    out_state->axis_y = g_axis_y.load(std::memory_order_relaxed);
    out_state->buttons = g_buttons.load(std::memory_order_relaxed) & kFaceButtonMask;
    if (out_state->active == 0) {
        out_state->axis_x = 0.0f;
        out_state->axis_y = 0.0f;
        out_state->buttons = 0;
    }
    return 1;
}

extern "C" JNIEXPORT void JNICALL
Java_com_kokocptt_don_MainActivity_nativeStart(JNIEnv*, jobject) {
    g_active.store(true, std::memory_order_release);
    __android_log_print(ANDROID_LOG_INFO, kLogTag, "Android host lifecycle: resumed");
}
extern "C" JNIEXPORT void JNICALL
Java_com_kokocptt_don_MainActivity_nativeStop(JNIEnv*, jobject) {
    g_active.store(false, std::memory_order_release);
    ClearInput();
    __android_log_print(ANDROID_LOG_INFO, kLogTag, "Android host lifecycle: paused");
}
extern "C" JNIEXPORT void JNICALL
Java_com_kokocptt_don_MainActivity_nativeSetInput(JNIEnv*, jobject, jfloat x, jfloat y, jint buttons) {
    if (!g_active.load(std::memory_order_acquire)) {
        ClearInput();
        return;
    }
    g_axis_x.store(ClampAxis(x), std::memory_order_relaxed);
    g_axis_y.store(ClampAxis(y), std::memory_order_relaxed);
    g_buttons.store(buttons & kFaceButtonMask, std::memory_order_relaxed);
}
extern "C" JNIEXPORT jstring JNICALL
Java_com_kokocptt_don_MainActivity_nativeInspectIso(JNIEnv* env, jobject, jint fd) {
    const std::string result = InspectPs2Iso(fd);
    __android_log_print(ANDROID_LOG_INFO, kLogTag, "%s", result.c_str());
    return env->NewStringUTF(result.c_str());
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_kokocptt_don_MainActivity_nativeStatus(JNIEnv* env, jobject) {
    constexpr char status[] =
        "Android ARM64 host loaded. Touch state is exposed through the native input API; "
        "PS2 runtime and GS renderer are not integrated yet.";
    return env->NewStringUTF(status);
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_kokocptt_don_MainActivity_nativeProbeRunner(JNIEnv* env, jobject) {
    // Load-only probe: never call the runner's main() from the Android UI thread.
    dlerror();
    void* handle = dlopen("libps2EntryRunner.so", RTLD_NOW | RTLD_LOCAL);
    if (handle == nullptr) {
        const char* error = dlerror();
        const std::string message = std::string("PS2 runner load failed: ") +
                                    (error != nullptr ? error : "unknown linker error");
        __android_log_print(ANDROID_LOG_ERROR, kLogTag, "%s", message.c_str());
        return env->NewStringUTF(message.c_str());
    }

    dlerror();
    void* entry = dlsym(handle, "main");
    const char* symbol_error = dlerror();
    const bool found = entry != nullptr && symbol_error == nullptr;
    dlclose(handle);

    const char* message = found
        ? "PS2 runner loaded; main entry found. Runner is not started yet."
        : "PS2 runner loaded, but exported main entry was not found.";
    __android_log_print(found ? ANDROID_LOG_INFO : ANDROID_LOG_ERROR, kLogTag, "%s", message);
    return env->NewStringUTF(message);
}
