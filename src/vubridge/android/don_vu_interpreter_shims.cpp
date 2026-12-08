// SPDX-License-Identifier: GPL-3.0-or-later
// Minimal interpreter-only PCSX2 environment for Android ARM64.
#include "don_vu_interpreter_prefix.h"
#include "common/CrashHandler.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
alignas(__pagealignsize) u8 eeHw[Ps2MemSize::Hardware];
alignas(16) cpuRegistersPack _cpuRegistersPack;
alignas(16) VURegs vuRegs[2];
DonVuEmuConfig don_vu_EmuConfig;
DonVuGifUnit don_vu_gifUnit;
DonVuVuThreadStub don_vu_vu1Thread;
BaseVUmicroCPU* CpuVU0 = nullptr;
BaseVUmicroCPU* CpuVU1 = nullptr;
static u32 s_pending_irq=0;
void hwIntcIrq(int n){if(n>=0&&n<32)s_pending_irq|=1u<<n;}
u32 donvu::TakeInterrupts(u32 mask){const u32 v=s_pending_irq&mask;s_pending_irq&=~mask;return v;}
void CPU_INT(EE_EventType,s32){}
static donvu::XgkickFn s_xgkick_fn=nullptr;
static void* s_xgkick_user=nullptr;
static std::vector<u8> s_gif_buf;
static u64 s_gif_packets=0;
static FPControlRegister s_host_fpcr=FPControlRegister::GetCurrent();
void donvu::SetHostFPCR(FPControlRegister v){s_host_fpcr=v;}
void donvu::SetXgkickCallback(XgkickFn fn,void* user){s_xgkick_fn=fn;s_xgkick_user=user;}
void donvu::GifReset(){s_gif_buf.clear();s_gif_packets=0;}
u64 donvu::GifPacketCount(){return s_gif_packets;}
static void GifDeliver(const u8* p,u32 n){if(s_xgkick_fn){const auto old=FPControlRegister::GetCurrent();FPControlRegister::SetCurrent(s_host_fpcr);s_xgkick_fn(s_xgkick_user,p,n);FPControlRegister::SetCurrent(old);}++s_gif_packets;}
static void GifEmitComplete(){size_t pos=0,start=0;while(pos+16<=s_gif_buf.size()){Gif_Tag tag(&s_gif_buf[pos]);const size_t end=pos+16+tag.len;if(end>s_gif_buf.size())break;pos=end;if(tag.tag.EOP){GifDeliver(&s_gif_buf[start],static_cast<u32>(pos-start));start=pos;}}if(start)s_gif_buf.erase(s_gif_buf.begin(),s_gif_buf.begin()+start);}
void DonVuGifPath::CopyGSPacketData(u8* p,u32 n,bool){s_gif_buf.insert(s_gif_buf.end(),p,p+n);}
u32 DonVuGifUnit::TransferGSPacketData(GIF_TRANSFER_TYPE,u8* p,u32 n,bool){s_gif_buf.insert(s_gif_buf.end(),p,p+n);GifEmitComplete();return n;}
u32 DonVuGifUnit::GetGSPacketSize(GIF_PATH path,u8* p,u32 offset,u32 size,bool flush){const u32 mask=path?~0u:0x3fffu;u32 count=0;for(;;){Gif_Tag tag(&p[offset&mask]);incTag(offset,count,16+tag.len);if(path==GIF_PATH_1&&count>=0x4000)return 0;if(count>=size)return size;if(((flush&&tag.tag.EOP)||!flush)&&(CHECK_XGKICKHACK||!REC_VU1))return count|(static_cast<u32>(tag.tag.EOP)<<31);if(tag.tag.EOP)return count;}}
void CrashHandler::WriteDumpForCaller(){}
[[noreturn]] void AbortWithMessage(const char* msg){std::fprintf(stderr,"[don-vu-arm64] fatal: %s\n",msg);std::abort();}
