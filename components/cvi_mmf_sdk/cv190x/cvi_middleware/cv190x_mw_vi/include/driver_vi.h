#ifndef __MW_DRIVER_VI_H__
#define __MW_DRIVER_VI_H__

long driver_vi_ioctl(unsigned int cmd, unsigned long arg);
int driver_vi_poll_event(void);
int driver_vi_poll_dbg(void);
int driver_vi_open(void);
int driver_vi_release(void);

enum poll_type {
	POLL_TYPE_EVENT = 0,
	POLL_TYPE_DBG,
};

static inline int driver_vi_poll(enum poll_type type)
{
	if (type == POLL_TYPE_EVENT)
		return driver_vi_poll_event();
	if (type == POLL_TYPE_DBG)
		return driver_vi_poll_dbg();

	return -1;
}

#endif /* __MW_DRIVER_VI_H__ */
