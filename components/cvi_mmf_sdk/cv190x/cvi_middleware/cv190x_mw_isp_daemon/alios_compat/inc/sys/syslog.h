/*
 * AliOS compatibility stub for <sys/syslog.h>
 * Linux glibc provides LOG_* macros; AliOS CSI syslog.h does NOT define these.
 * We provide them here so that #include <sys/syslog.h> works on AliOS.
 */

#ifndef _ALIOS_SYS_SYSLOG_H_
#define _ALIOS_SYS_SYSLOG_H_

#define LOG_EMERG	0	/* system is unusable */
#define LOG_ALERT	1	/* action must be taken immediately */
#define LOG_CRIT	2	/* critical conditions */
#define LOG_ERR		3	/* error conditions */
#define LOG_WARNING	4	/* warning conditions */
#define LOG_NOTICE	5	/* normal but significant condition */
#define LOG_INFO	6	/* informational */
#define LOG_DEBUG	7	/* debug-level messages */

#endif /* _ALIOS_SYS_SYSLOG_H_ */
