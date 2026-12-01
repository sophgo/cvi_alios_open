#ifndef __EFUSE_FASTBOOT_H__
#define __EFUSE_FASTBOOT_H__

#ifdef CONFIG_USE_PHOBOS3_MW
#include "../../param/include/cvi_phobos3_compat.h"
#else
#include "cvi_efuse.h"
#include "cvi_misc.h"
#include "cvi_sys.h"
#include "drv/efuse.h"
#endif

void efuse_fastboot();

#endif
