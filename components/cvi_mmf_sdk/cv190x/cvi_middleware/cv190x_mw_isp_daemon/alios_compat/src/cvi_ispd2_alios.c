/*
 * AliOS-specific implementations for cvi_ispd2 / cvi_mw_isp.
 * This file lives under alios_compat/ so it is ONLY compiled for AliOS targets.
 * No RTOS_ALIOS guards needed.
 *
 * DO NOT add symbols already provided by:
 *   - libcv190x_mw_isp (clog_output, clog_output_raw)
 *   - lwip (poll, send, recv, accept, socket, bind, listen, etc.)
 *   - cvi_osdrv (signal, popen, pclose)
 */

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <stdint.h>
#include "lwip/sockets.h"
#include <lwip/inet.h>
#include "aos/hal/i2c.h"

/* ------------------------------------------------------------------ */
/* I2C user-space API — wraps AliOS HAL                               */
/* Linux uses i2c-dev (/dev/i2c-X) with ioctl(I2C_RDWR);               */
/* AliOS uses hal_i2c_* which combines init + transfer in one API.    */
/*                                                                    */
/* peri.h declares:                                                   */
/*   int i2cInit(uint8_t i2c_bus, uint8_t slave_addr);               */
/*   void i2cExit(void);                                              */
/*   int i2cRead(uint16_t addr, unsigned int addr_nbytes,            */
/*               uint8_t *buffer, unsigned int data_nbytes);         */
/*   int i2cWrite(uint16_t addr, unsigned int addr_nbytes,           */
/*                uint8_t *buffer, unsigned int data_nbytes);        */
/* ------------------------------------------------------------------ */

static i2c_dev_t s_i2c_dev;
static int s_i2c_initialized = 0;

void i2cExit(void)
{
	if (s_i2c_initialized) {
		/* AliOS HAL may not provide hal_i2c_finalize; just mark inactive */
		s_i2c_initialized = 0;
	}
}

int i2cInit(uint8_t i2c_bus, uint8_t slave_addr)
{
	if (s_i2c_initialized)
		i2cExit();

	memset(&s_i2c_dev, 0, sizeof(s_i2c_dev));
	s_i2c_dev.port = i2c_bus;
	s_i2c_dev.config.mode = I2C_MODE_MASTER;
	s_i2c_dev.config.dev_addr = slave_addr;
	s_i2c_dev.config.address_width = I2C_HAL_ADDRESS_WIDTH_7BIT;
	s_i2c_dev.config.freq = I2C_BUS_BIT_RATES_400K;

	if (hal_i2c_init(&s_i2c_dev) != 0)
		return -1;

	s_i2c_initialized = 1;
	return 0;
}

int i2cRead(uint16_t addr, unsigned int addr_nbytes, uint8_t *buffer,
	    unsigned int data_nbytes)
{
	uint8_t tx_buf[2];
	int32_t ret;

	if (!s_i2c_initialized || buffer == NULL || data_nbytes == 0)
		return -1;

	if (addr_nbytes > 2)
		return -1;

	/* Build register address bytes (big-endian, as typical for I2C sensors) */
	if (addr_nbytes == 2) {
		tx_buf[0] = (addr >> 8) & 0xFF;
		tx_buf[1] = addr & 0xFF;
	} else {
		tx_buf[0] = addr & 0xFF;
	}

	/* Step 1: write register address */
	ret = hal_i2c_master_send(&s_i2c_dev, s_i2c_dev.config.dev_addr,
				  tx_buf, addr_nbytes, HAL_WAIT_FOREVER);
	if (ret != 0)
		return -1;

	/* Step 2: read data bytes */
	ret = hal_i2c_master_recv(&s_i2c_dev, s_i2c_dev.config.dev_addr,
				  buffer, (uint16_t)data_nbytes, HAL_WAIT_FOREVER);
	if (ret != 0)
		return -1;

	return 0;
}

int i2cWrite(uint16_t addr, unsigned int addr_nbytes, uint8_t *buffer,
	     unsigned int data_nbytes)
{
	uint8_t tx_buf[258]; /* 2 addr bytes + 256 data bytes max */
	int32_t ret;

	if (!s_i2c_initialized || buffer == NULL || data_nbytes == 0)
		return -1;

	if (addr_nbytes > 2 || data_nbytes > 256)
		return -1;

	/* Build register address bytes (big-endian) */
	if (addr_nbytes == 2) {
		tx_buf[0] = (addr >> 8) & 0xFF;
		tx_buf[1] = addr & 0xFF;
	} else {
		tx_buf[0] = addr & 0xFF;
	}

	/* Append data bytes */
	memcpy(tx_buf + addr_nbytes, buffer, data_nbytes);

	ret = hal_i2c_master_send(&s_i2c_dev, s_i2c_dev.config.dev_addr,
				  tx_buf, (uint16_t)(addr_nbytes + data_nbytes),
				  HAL_WAIT_FOREVER);
	return (ret == 0) ? 0 : -1;
}

/* ------------------------------------------------------------------ */
/* pipe() emulation on AliOS: uses a pair of connected TCP sockets    */
/* (localhost loopback) to provide the same read/write fd semantics   */
/* as Linux pipe() for the self-pipe wake-up pattern in telemetry.    */
/* ------------------------------------------------------------------ */

int pipe(int fds[2])
{
	int listener = -1;
	struct sockaddr_in addr;
	socklen_t addrlen = sizeof(addr);

	if (fds == NULL)
		return -1;

	/* create a TCP listener on loopback, port 0 = let OS pick */
	listener = socket(AF_INET, SOCK_STREAM, 0);
	if (listener < 0)
		return -1;

	memset(&addr, 0, sizeof(addr));
	addr.sin_family = AF_INET;
	addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	addr.sin_port = 0; /* any free port */

	if (bind(listener, (struct sockaddr *)&addr, sizeof(addr)) != 0) {
		close(listener);
		return -1;
	}

	/* find out which port we got */
	if (getsockname(listener, (struct sockaddr *)&addr, &addrlen) != 0) {
		close(listener);
		return -1;
	}

	if (listen(listener, 1) != 0) {
		close(listener);
		return -1;
	}

	/* fds[0] = read end (accepted connection) */
	/* fds[1] = write end (client connection)  */
	fds[0] = -1;
	fds[1] = -1;

	/* client side: connect */
	fds[1] = socket(AF_INET, SOCK_STREAM, 0);
	if (fds[1] < 0)
		goto fail;

	if (connect(fds[1], (struct sockaddr *)&addr, sizeof(addr)) != 0)
		goto fail;

	/* server side: accept */
	fds[0] = accept(listener, NULL, NULL);
	if (fds[0] < 0)
		goto fail;

	/* both ends non-blocking, matching Linux pipe O_NONBLOCK behavior */
	{
		int flags;

		flags = fcntl(fds[0], F_GETFL, 0);
		if (flags >= 0)
			fcntl(fds[0], F_SETFL, flags | O_NONBLOCK);
		flags = fcntl(fds[1], F_GETFL, 0);
		if (flags >= 0)
			fcntl(fds[1], F_SETFL, flags | O_NONBLOCK);
	}

	close(listener);
	return 0;

fail:
	if (fds[0] >= 0) close(fds[0]);
	if (fds[1] >= 0) close(fds[1]);
	close(listener);
	fds[0] = -1;
	fds[1] = -1;
	return -1;
}

/* ------------------------------------------------------------------ */
/* POSIX / Linux interfaces not available on AliOS                    */
/* ------------------------------------------------------------------ */

FILE *popen(const char *command, const char *type)
{
	(void)command; (void)type;
	return NULL;
}

int pclose(FILE *stream)
{
	(void)stream;
	return -1;
}
