/**
 * @file module.h
 * @brief Static driver function registration and one-click execution
 *
 * Usage:
 *   1. Define a driver function:  int my_driver_init(void) { ... }
 *   2. Register it statically:    ALIOS_MODULE_REGISTER(my_driver_init);
 *   3. Run all registered:        module_init();
 */

#ifndef __MODULE_H__
#define __MODULE_H__

#ifdef __cplusplus
extern "C" {
#endif

#define SECTION(x) __attribute__((section(x)))
#define USED       __attribute__((used))

typedef int (*driver_init_func)(void);


/**
 * @brief Statically register a driver function into ModuleDriverInit section.
 *        All registered functions will be executed by module_init().
 */
#define ALIOS_MODULE_REGISTER(func) \
    USED const driver_init_func __module_drv_##func SECTION("ModuleDriverInit") = func


/** Begin marker of the ModuleDriverInit section (defined in linker script) */
extern const driver_init_func _module_driver_init_begin[];

/** End marker of the ModuleDriverInit section (defined in linker script) */
extern const driver_init_func _module_driver_init_end[];



/**
 * @brief Run all driver functions registered via ALIOS_MODULE_INIT.
 */
void module_init(void);


#ifdef __cplusplus
}
#endif

#endif /* CVI_MODULE_H */
