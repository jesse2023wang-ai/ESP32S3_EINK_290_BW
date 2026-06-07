#include <string.h>  // 添加此行用于memset
#include "bsp_spi.h"
#include "esp_log.h"

static const char *TAG = "BSP_SPI";

esp_err_t bsp_spi_bus_initialize(spi_host_device_t host, const spi_bus_config_t *buscfg, int dma_chan)
{
    esp_err_t ret = spi_bus_initialize(host, buscfg, dma_chan);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to initialize SPI bus: %s", esp_err_to_name(ret));
    }
    return ret;
}

esp_err_t bsp_spi_bus_add_device(spi_host_device_t host_id,
                                const spi_device_interface_config_t *devcfg,
                                spi_bus_device_handle_t *dev_handle)
{
    esp_err_t ret = spi_bus_add_device(host_id, devcfg, dev_handle);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to add SPI device: %s", esp_err_to_name(ret));
    }
    return ret;
}

esp_err_t bsp_spi_write_byte(spi_bus_device_handle_t handle, const uint8_t *data, int length)
{
    spi_transaction_t t;
    memset(&t, 0, sizeof(t));       // Zero out the transaction
    t.length = length * 8;          // Length is in bits
    t.tx_buffer = data;             // Data to be sent

    esp_err_t ret = spi_device_transmit(handle, &t);  // Transmit!
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to transmit SPI data: %s", esp_err_to_name(ret));
    }
    return ret;
}