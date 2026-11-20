/*
 * FlashDriverInterface.h
 *
 *  Created on: Mar 26, 2026
 *      Author: alex
 */

#ifndef FLASHDRIVER_FLASHDRIVERINTERFACE_H_
#define FLASHDRIVER_FLASHDRIVERINTERFACE_H_

#include <stdint.h>

/*
  Name  : CRC-32
  Poly  : 0x04C11DB7    x^32 + x^26 + x^23 + x^22 + x^16 + x^12 + x^11
                       + x^10 + x^8 + x^7 + x^5 + x^4 + x^2 + x + 1
  Init  : 0xFFFFFFFF
  Revert: true
  XorOut: 0xFFFFFFFF
  Check : 0xCBF43926 ("123456789")
  MaxLen: 268 435 455 байт (2 147 483 647 бит) - обнаружение
   одинарных, двойных, пакетных и всех нечетных ошибок
*/
inline uint32_t crc32(uint8_t *buf, size_t len)
{
	uint32_t crc_table[256];
	uint32_t crc; int i, j;

    for (i = 0; i < 256; i++)
    {
        crc = i;
        for (j = 0; j < 8; j++)
            crc = crc & 1 ? (crc >> 1) ^ 0xEDB88320UL : crc >> 1;

        crc_table[i] = crc;
    };

    crc = 0xFFFFFFFFUL;

    while (len--)
        crc = crc_table[(crc ^ *buf++) & 0xFF] ^ (crc >> 8);

    return crc ^ 0xFFFFFFFFUL;
}

class FlashDriverInterface
{
public:
	~FlashDriverInterface() {};
	virtual bool isInit() = 0;
	virtual bool read(uint32_t addr, uint8_t* data, uint32_t len) = 0;
	virtual bool write(uint32_t addr, const uint8_t* data, uint32_t len) = 0;
};

#endif /* FLASHDRIVER_FLASHDRIVERINTERFACE_H_ */
