#include "osal.h"
#include "cif_ioctl.h"

extern struct cif_dev *g_cif_pdev;
extern int cif_driver_init(void);
extern void cif_driver_exit(void);

int driver_cif_init(void)
{
	return cif_driver_init();
}

void driver_cif_exit(void)
{
	cif_driver_exit();
}

long driver_cif_ioctl(unsigned int cmd, unsigned long arg)
{
	const osal_ioctl_cmd *cmd_list = cif_ioctl_get_cmd();
	int count = cif_ioctl_get_cmd_cnt();
	int i;

	for (i = 0; i < count; i++) {
		if (cmd_list[i].cmd == cmd)
			return cmd_list[i].handler(cmd, (void *)arg, g_cif_pdev);
	}

	return -1;
}
