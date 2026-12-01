/*
 * AliOS compatibility stub for <dlfcn.h>
 * cv190x phobos3 does not support dynamic loading; stubs return failure.
 */

#ifndef _ALIOS_DLFCN_H_
#define _ALIOS_DLFCN_H_

#define RTLD_LAZY	1
#define RTLD_NOW	2
#define RTLD_GLOBAL	4

static inline void *dlopen(const char *filename, int flags)
{
	(void)filename;
	(void)flags;
	return ((void *)0);
}

static inline char *dlerror(void)
{
	return (char *)"dlopen not supported on AliOS";
}

static inline void *dlsym(void *handle, const char *symbol)
{
	(void)handle;
	(void)symbol;
	return ((void *)0);
}

static inline int dlclose(void *handle)
{
	(void)handle;
	return 0;
}

#endif /* _ALIOS_DLFCN_H_ */
