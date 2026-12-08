#include "don_android_input.h"

#include <jni.h>
#include <android/log.h>
#include <android/native_window.h>
#include <android/native_window_jni.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <dlfcn.h>
#include <cerrno>
#include <cstdio>
#include <fcntl.h>
#include <sys/stat.h>
#include <string>
#include <unistd.h>
#include <vector>
#include <mutex>
#include <climits>

namespace {
constexpr char kLogTag[] = "DON-Android";
constexpr int kFaceButtonMask = 0x0f;
std::atomic<bool> g_active{false};
std::atomic<float> g_axis_x{0.0f};
std::atomic<float> g_axis_y{0.0f};
std::atomic<int> g_buttons{0};
std::mutex g_native_window_mutex;
ANativeWindow* g_native_window = nullptr;
int g_native_window_width = 0;
int g_native_window_height = 0;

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


bool ResolveBootElf(int fd, IsoEntry* boot_elf, std::string* boot_name) {
    constexpr size_t kSector = 2048;
    std::array<unsigned char, kSector> pvd{};
    if (!ReadAt(fd, pvd.data(), pvd.size(), static_cast<off_t>(16 * kSector)) ||
        pvd[0] != 1 || std::memcmp(pvd.data() + 1, "CD001", 5) != 0 || pvd[6] != 1)
        return false;
    const uint32_t root_extent = ReadLe32(pvd.data() + 158);
    const uint32_t root_size = ReadLe32(pvd.data() + 166);
    if (root_extent == 0 || root_size == 0 || root_size > 16U * 1024U * 1024U)
        return false;
    IsoEntry system_cnf{};
    if (!FindRootEntry(fd, root_extent, root_size, "SYSTEM.CNF", &system_cnf) ||
        system_cnf.directory || system_cnf.size == 0 || system_cnf.size > 4096)
        return false;
    std::array<char, 4097> config{};
    if (!ReadAt(fd, config.data(), system_cnf.size,
                static_cast<off_t>(system_cnf.extent) * kSector))
        return false;
    const std::string config_text(config.data(), system_cnf.size);
    size_t line_start = 0;
    while (line_start < config_text.size()) {
        const size_t line_end = config_text.find_first_of("\r\n", line_start);
        const std::string line = config_text.substr(line_start,
            line_end == std::string::npos ? std::string::npos : line_end - line_start);
        const size_t equals = line.find('=');
        if (equals != std::string::npos) {
            std::string key = line.substr(0, equals);
            key.erase(std::remove_if(key.begin(), key.end(),
                [](unsigned char ch) { return std::isspace(ch) != 0; }), key.end());
            std::transform(key.begin(), key.end(), key.begin(),
                [](unsigned char ch) { return static_cast<char>(std::toupper(ch)); });
            if (key == "BOOT2") {
                std::string value = line.substr(equals + 1);
                const size_t slash = value.find_last_of("\\/");
                value = value.substr(slash == std::string::npos ? 0 : slash + 1);
                value.erase(std::remove_if(value.begin(), value.end(),
                    [](unsigned char ch) { return std::isspace(ch) != 0; }), value.end());
                *boot_name = NormalizeIsoName(value);
                break;
            }
        }
        if (line_end == std::string::npos) break;
        line_start = line_end + 1;
    }
    if (boot_name->empty()) return false;
    // Only allow a plain ISO filename; never let disc metadata escape filesDir.
    for (unsigned char ch : *boot_name) {
        if (!(std::isalnum(ch) || ch == '_' || ch == '-' || ch == '.')) return false;
    }
    return FindRootEntry(fd, root_extent, root_size, *boot_name, boot_elf) &&
           !boot_elf->directory && boot_elf->size >= 52 &&
           boot_elf->size <= 512U * 1024U * 1024U;
}

bool ValidatePs2Elf(int fd, const IsoEntry& entry) {
    std::array<unsigned char, 52> header{};
    const uint64_t base = static_cast<uint64_t>(entry.extent) * 2048U;
    if (base > static_cast<uint64_t>(INT64_MAX) ||
        !ReadAt(fd, header.data(), header.size(), static_cast<off_t>(base)))
        return false;
    if (header[0] != 0x7f || header[1] != 'E' || header[2] != 'L' || header[3] != 'F' ||
        header[4] != 1 || header[5] != 1 || header[6] != 1 ||
        header[16] != 2 || header[17] != 0 ||
        header[18] != 8 || header[19] != 0)
        return false;
    const uint32_t phoff = ReadLe32(header.data() + 28);
    const uint16_t ehsize = static_cast<uint16_t>(header[40] | (header[41] << 8U));
    const uint16_t phentsize = static_cast<uint16_t>(header[42] | (header[43] << 8U));
    const uint16_t phnum = static_cast<uint16_t>(header[44] | (header[45] << 8U));
    if (ehsize < 52 || phentsize < 32 || phnum == 0 || phnum > 128) return false;
    const uint64_t table_end = static_cast<uint64_t>(phoff) +
                               static_cast<uint64_t>(phentsize) * phnum;
    if (table_end > entry.size) return false;
    std::vector<unsigned char> table(static_cast<size_t>(phentsize) * phnum);
    if (!ReadAt(fd, table.data(), table.size(),
                static_cast<off_t>(base + phoff))) return false;
    for (uint16_t i = 0; i < phnum; ++i) {
        const unsigned char* ph = table.data() + static_cast<size_t>(i) * phentsize;
        if (ReadLe32(ph) != 1) continue; // PT_LOAD
        const uint32_t file_offset = ReadLe32(ph + 4);
        const uint32_t file_size = ReadLe32(ph + 16);
        if (static_cast<uint64_t>(file_offset) + file_size > entry.size) return false;
    }
    return true;
}

std::string ExtractPs2BootElf(int fd, const std::string& files_dir) {
    IsoEntry boot{};
    std::string boot_name;
    if (!ResolveBootElf(fd, &boot, &boot_name))
        return "Ekstraksi gagal: file BOOT2 tidak ditemukan atau ukuran tidak valid.";
    if (!ValidatePs2Elf(fd, boot))
        return "File BOOT2 ditemukan, tetapi header bukan ELF32 little-endian MIPS yang valid.";

    const uint64_t source_offset = static_cast<uint64_t>(boot.extent) * 2048U;
    if (source_offset > static_cast<uint64_t>(INT64_MAX) ||
        source_offset + boot.size > static_cast<uint64_t>(INT64_MAX))
        return "Ekstraksi gagal: offset ISO melampaui batas aman.";

    const std::string final_path = files_dir + "/" + boot_name;
    const std::string temp_path = final_path + ".part";
    const int output = open(temp_path.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
    if (output < 0)
        return "Gagal membuat file ELF internal: " + std::string(std::strerror(errno));

    std::array<unsigned char, 64 * 1024> buffer{};
    uint32_t copied = 0;
    bool ok = true;
    while (copied < boot.size) {
        const size_t amount = std::min<size_t>(buffer.size(), boot.size - copied);
        if (!ReadAt(fd, buffer.data(), amount,
                    static_cast<off_t>(source_offset + copied))) {
            ok = false;
            break;
        }
        size_t written = 0;
        while (written < amount) {
            const ssize_t n = write(output, buffer.data() + written, amount - written);
            if (n < 0 && errno == EINTR) continue;
            if (n <= 0) { ok = false; break; }
            written += static_cast<size_t>(n);
        }
        if (!ok) break;
        copied += static_cast<uint32_t>(amount);
    }
    if (ok && fsync(output) != 0) ok = false;
    if (close(output) != 0) ok = false;
    if (!ok || copied != boot.size) {
        unlink(temp_path.c_str());
        return "Ekstraksi ELF gagal saat menyalin data ISO.";
    }
    if (rename(temp_path.c_str(), final_path.c_str()) != 0) {
        const std::string error = std::strerror(errno);
        unlink(temp_path.c_str());
        return "Gagal menyimpan ELF internal: " + error;
    }
    return "ELF PS2 berhasil diekstrak dan divalidasi.\nFile: " + final_path +
           "\nUkuran: " + std::to_string(boot.size) + " byte.\nRuntime belum menjalankan game.";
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
Java_com_kokocptt_don_MainActivity_nativeExtractBootElf(JNIEnv* env, jobject, jint fd, jstring directory) {
    if (directory == nullptr) return env->NewStringUTF("Direktori internal aplikasi tidak tersedia.");
    const char* path = env->GetStringUTFChars(directory, nullptr);
    if (path == nullptr) return env->NewStringUTF("Gagal membaca direktori internal aplikasi.");
    const std::string result = ExtractPs2BootElf(fd, path);
    env->ReleaseStringUTFChars(directory, path);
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


extern "C" JNIEXPORT void JNICALL
Java_com_kokocptt_don_RuntimeActivity_nativeRuntimeStart(JNIEnv*, jobject) {
    g_active.store(true, std::memory_order_release);
    __android_log_print(ANDROID_LOG_INFO, kLogTag, "Runtime overlay active");
}
extern "C" JNIEXPORT void JNICALL
Java_com_kokocptt_don_RuntimeActivity_nativeRuntimeStop(JNIEnv*, jobject) {
    g_active.store(false, std::memory_order_release);
    ClearInput();
    __android_log_print(ANDROID_LOG_INFO, kLogTag, "Runtime overlay inactive");
}
extern "C" JNIEXPORT void JNICALL
Java_com_kokocptt_don_RuntimeActivity_nativeRuntimeInput(JNIEnv*, jobject, jfloat x, jfloat y, jint buttons) {
    if (!g_active.load(std::memory_order_acquire)) {
        ClearInput();
        return;
    }
    g_axis_x.store(ClampAxis(x), std::memory_order_relaxed);
    g_axis_y.store(ClampAxis(y), std::memory_order_relaxed);
    g_buttons.store(buttons & kFaceButtonMask, std::memory_order_relaxed);
}

// Returns an acquired ANativeWindow reference. The caller must release it with
// don_android_release_native_window(). Dimensions are copied while the window is locked.
extern "C" ANativeWindow* don_android_acquire_native_window(int* width, int* height) {
    std::lock_guard<std::mutex> lock(g_native_window_mutex);
    if (g_native_window == nullptr) return nullptr;
    ANativeWindow_acquire(g_native_window);
    if (width != nullptr) *width = g_native_window_width;
    if (height != nullptr) *height = g_native_window_height;
    return g_native_window;
}

extern "C" void don_android_release_native_window(ANativeWindow* window) {
    if (window != nullptr) ANativeWindow_release(window);
}

extern "C" JNIEXPORT void JNICALL
Java_com_kokocptt_don_RuntimeActivity_nativeSetSurface(JNIEnv* env, jobject, jobject surface,
                                                        jint width, jint height) {
    ANativeWindow* next = surface != nullptr ? ANativeWindow_fromSurface(env, surface) : nullptr;
    ANativeWindow* previous = nullptr;
    {
        std::lock_guard<std::mutex> lock(g_native_window_mutex);
        previous = g_native_window;
        g_native_window = next;
        g_native_window_width = next != nullptr && width > 0 ? width : 0;
        g_native_window_height = next != nullptr && height > 0 ? height : 0;
    }
    if (previous != nullptr) ANativeWindow_release(previous);
    __android_log_print(ANDROID_LOG_INFO, kLogTag, "Native surface %s (%dx%d)",
                        next != nullptr ? "attached" : "detached",
                        next != nullptr ? width : 0, next != nullptr ? height : 0);
}
