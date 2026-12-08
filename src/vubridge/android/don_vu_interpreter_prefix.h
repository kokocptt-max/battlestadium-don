// SPDX-License-Identifier: GPL-3.0-or-later
//
// ARM64 interpreter-only forced include. Deliberately excludes x86 EE and microVU headers.
#pragma once

#include "PrecompiledHeader.h"
#include "Common.h"
#include "Config.h"
#include "GS.h"
#include "Gif.h"
#include "Gif_Unit.h"
#include "MTVU.h"
#include "R5900.h"
#include "R5900OpcodeTables.h"
#include "VU.h"
#include "VUflags.h"
#include "VUmicro.h"
#include "VUops.h"
#include "Vif.h"
#include "Vif_Dma.h"

#include "common/FPControl.h"
#include "common/AlignedMalloc.h"
#include "common/FileSystem.h"
#include "common/Path.h"
#include "common/Perf.h"
#include "common/StringUtil.h"

#include "../shim/don_vu_shim.h"

#undef THREAD_VU1
#define THREAD_VU1 false

#define EmuConfig don_vu_EmuConfig
#define gifUnit don_vu_gifUnit
#define vu1Thread don_vu_vu1Thread
