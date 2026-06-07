#ifndef BSP_SPI_H
#define BSP_SPI_H

#ifdef __cplusplus
extern "C" {
#endif

#include "driver/spi_master.h"

/**
 * @brief SPI总线设备句柄类型定义
 */
typedef spi_device_handle_t spi_bus_device_handle_t;
typedef spi_host_device_t spi_bus_handle_t;

/**
 * @brief 初始化SPI总线
 * 
 * @param host SPI主机
 * @param buscfg SPI总线配置
 * @param dma_chan DMA通道
 * @return esp_err_t 返回ESP_OK表示成功，否则表示失败
 */
esp_err_t bsp_spi_bus_initialize(spi_host_device_t host, const spi_bus_config_t *buscfg, int dma_chan);

/**
 * @brief 添加SPI设备
 * 
 * @param handle SPI主机
 * @param devcfg SPI设备配置
 * @param dev_handle 返回的SPI设备句柄
 * @return esp_err_t 返回ESP_OK表示成功，否则表示失败
 */
esp_err_t bsp_spi_bus_add_device(spi_host_device_t handle, const spi_device_interface_config_t *devcfg, spi_bus_device_handle_t *dev_handle);

/**
 * @brief 添加SPI设备
 * 
 * @param host_id SPI主机ID
 * @param devcfg SPI设备配置
 * @param dev_handle 返回的SPI设备句柄
 * @return esp_err_t 返回ESP_OK表示成功，否则表示失败
 */
esp_err_t bsp_spi_bus_add_device(spi_host_device_t host_id, 
                                const spi_device_interface_config_t *devcfg, 
                                spi_bus_device_handle_t *dev_handle);

/**
 * @brief 通过SPI总线发送一个字节
 * 
 * @param handle SPI设备句柄
 * @param data 要发送的数据
 * @param length 数据长度
 * @return esp_err_t 返回ESP_OK表示成功，否则表示失败
 */
esp_err_t bsp_spi_write_byte(spi_bus_device_handle_t handle, const uint8_t *data, int length);

#ifdef __cplusplus
}
#endif

#endif // BSP_SPI_H