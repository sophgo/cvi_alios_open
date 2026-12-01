#include "module.h"


void module_init(void)
{
    const driver_init_func *fn;

    for (fn = _module_driver_init_begin; fn < _module_driver_init_end; fn++) {
        if (*fn) {
            (*fn)();
        }
    }
}

