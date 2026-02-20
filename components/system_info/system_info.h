/**
 * @file system_info.h
 * @brief Sistem bilgisi loglama modulu public API tanimlari.
 *
 * Flash bellek boyutu ve RAM kullanim bilgilerini
 * seri port uzerinden loglamak icin fonksiyonlar sunar.
 */

#ifndef SYSTEM_INFO_H
#define SYSTEM_INFO_H

void log_flash_info(void);
void log_ram_info(void);

#endif /* SYSTEM_INFO_H */
