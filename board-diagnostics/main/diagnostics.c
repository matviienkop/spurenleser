#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "driver/uart.h"
#include "driver/spi_master.h"
#include "driver/sdspi_host.h"
#include "sdmmc_cmd.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_bt.h"
#include "esp_chip_info.h"
#include "esp_event.h"
#include "esp_flash.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_psram.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "nvs_flash.h"
#include "gnss_fields.h"

static const char *TAG = "DIAG";
static unsigned failures;
static char response[4096];
static const uart_port_t MODEM_UART = UART_NUM_1;

static bool check(const char *test, esp_err_t err)
{
    if (err == ESP_OK) {
        ESP_LOGI(TAG, "PASS %s", test);
        return true;
    }
    ++failures;
    ESP_LOGE(TAG, "FAIL %s: %s", test, esp_err_to_name(err));
    return false;
}

static void memory_test(void)
{
    esp_chip_info_t chip;
    esp_chip_info(&chip);
    ESP_LOGI(TAG, "IDF=%s cores=%d revision=%d reset_reason=%d",
             esp_get_idf_version(), chip.cores, chip.revision, esp_reset_reason());
    uint32_t flash_size = 0;
    if (check("flash identification", esp_flash_get_size(NULL, &flash_size))) {
        ESP_LOGI(TAG, "Flash=%" PRIu32 " bytes", flash_size);
        check("expected 16 MiB flash", flash_size == 16 * 1024 * 1024 ? ESP_OK : ESP_FAIL);
    }
    size_t psram = esp_psram_is_initialized() ? esp_psram_get_size() : 0;
    ESP_LOGI(TAG, "Physical PSRAM=%u bytes; heap-accessible PSRAM=%u bytes",
             (unsigned)psram, (unsigned)heap_caps_get_total_size(MALLOC_CAP_SPIRAM));
    check("expected 8 MiB PSRAM", psram == 8 * 1024 * 1024 ? ESP_OK : ESP_FAIL);
    size_t count = 1024 * 1024 / sizeof(uint32_t);
    uint32_t *buffer = heap_caps_malloc(count * sizeof(*buffer), MALLOC_CAP_SPIRAM);
    if (!check("allocate 1 MiB PSRAM test buffer", buffer ? ESP_OK : ESP_ERR_NO_MEM)) {
        return;
    }
    bool passed = true;
    for (unsigned pass = 0; pass < 2; ++pass) {
        for (size_t i = 0; i < count; ++i) {
            buffer[i] = ((uint32_t)i * 2654435761U) ^ (pass ? 0xAAAAAAAAU : 0x55555555U);
        }
        for (size_t i = 0; i < count; ++i) {
            uint32_t expected = ((uint32_t)i * 2654435761U) ^ (pass ? 0xAAAAAAAAU : 0x55555555U);
            if (buffer[i] != expected) {
                passed = false;
                break;
            }
        }
        vTaskDelay(pdMS_TO_TICKS(1));
    }
    free(buffer);
    check("PSRAM two-pattern read/write, 1 MiB", passed ? ESP_OK : ESP_FAIL);
}

static void wifi_test(void)
{
    if (!check("NVS init", nvs_flash_init())) return;
    if (!check("network stack init", esp_netif_init())) return;
    if (!check("event loop init", esp_event_loop_create_default())) return;
    wifi_init_config_t config = WIFI_INIT_CONFIG_DEFAULT();
    if (!check("Wi-Fi init", esp_wifi_init(&config))) return;
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    if (check("Wi-Fi start", esp_wifi_start())) {
        wifi_scan_config_t scan = {.scan_type = WIFI_SCAN_TYPE_PASSIVE};
        if (check("Wi-Fi passive scan", esp_wifi_scan_start(&scan, true))) {
            uint16_t count = 0;
            ESP_ERROR_CHECK(esp_wifi_scan_get_ap_num(&count));
            ESP_LOGI(TAG, "Wi-Fi visible AP count=%u; SSIDs not logged", count);
            if (!count) ESP_LOGW(TAG, "UNVERIFIED Wi-Fi reception: no access points found");
            esp_wifi_clear_ap_list();
        }
        ESP_ERROR_CHECK(esp_wifi_stop());
    }
    ESP_ERROR_CHECK(esp_wifi_deinit());
}

static void bluetooth_test(void)
{
    esp_bt_controller_config_t config = BT_CONTROLLER_INIT_CONFIG_DEFAULT();
    if (!check("BLE controller init", esp_bt_controller_init(&config))) return;
    if (check("BLE controller enable", esp_bt_controller_enable(ESP_BT_MODE_BLE))) {
        ESP_ERROR_CHECK(esp_bt_controller_disable());
    }
    ESP_ERROR_CHECK(esp_bt_controller_deinit());
    ESP_LOGW(TAG, "UNVERIFIED BLE radio link: controller-only test");
}

#ifdef CONFIG_DIAG_TEST_SD
static void sd_test(void)
{
    sdmmc_host_t host = SDSPI_HOST_DEFAULT();
    host.max_freq_khz = SDMMC_FREQ_PROBING;
    spi_bus_config_t bus = {
        .mosi_io_num = 15, .miso_io_num = 2, .sclk_io_num = 14,
        .quadwp_io_num = -1, .quadhd_io_num = -1, .max_transfer_sz = 512,
    };
    if (!check("SD SPI bus init", spi_bus_initialize(host.slot, &bus, SPI_DMA_CH_AUTO))) return;
    if (!check("SD SPI host init", sdspi_host_init())) {
        spi_bus_free(host.slot);
        return;
    }
    sdspi_device_config_t device = SDSPI_DEVICE_CONFIG_DEFAULT();
    device.gpio_cs = 13;
    device.host_id = host.slot;
    sdspi_dev_handle_t handle;
    esp_err_t err = sdspi_host_init_device(&device, &handle);
    if (check("SD SPI device init", err)) {
        host.slot = handle;
        sdmmc_card_t card = {0};
        err = sdmmc_card_init(&host, &card);
        if (err == ESP_OK) {
            uint8_t *sector = heap_caps_malloc(512, MALLOC_CAP_DMA);
            if (check("SD read buffer", sector ? ESP_OK : ESP_ERR_NO_MEM)) {
                const size_t sectors[] = {0, card.csd.capacity / 2, card.csd.capacity - 1};
                for (unsigned i = 0; i < 3; ++i) {
                    ESP_LOGI(TAG, "SD read-only probe LBA=%u", (unsigned)sectors[i]);
                    check("SD sector read (no writes)", sdmmc_read_sectors(&card, sector, sectors[i], 1));
                }
                ESP_LOGI(TAG, "SD capacity=%" PRIu64 " bytes", (uint64_t)card.csd.capacity * card.csd.sector_size);
                free(sector);
            }
        } else {
            ESP_LOGW(TAG, "UNVERIFIED SD card: %s; absent card and wiring/card faults are not distinguished", esp_err_to_name(err));
        }
        sdspi_host_remove_device(handle);
    }
    sdspi_host_deinit();
    spi_bus_free(device.host_id);
}

#endif

static void adc_test(void)
{
    adc_oneshot_unit_handle_t unit;
    adc_oneshot_unit_init_cfg_t config = {.unit_id = ADC_UNIT_1};
    if (!check("ADC init", adc_oneshot_new_unit(&config, &unit))) return;
    adc_oneshot_chan_cfg_t channel = {.atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_DEFAULT};
    adc_channel_t channels[] = {ADC_CHANNEL_7, ADC_CHANNEL_0};
    const char *names[] = {"battery GPIO35", "solar GPIO36"};
    for (unsigned i = 0; i < 2; ++i) {
        ESP_ERROR_CHECK(adc_oneshot_config_channel(unit, channels[i], &channel));
        int raw;
        if (check(names[i], adc_oneshot_read(unit, channels[i], &raw))) {
            ESP_LOGI(TAG, "%s ADC raw=%d (not a calibrated voltage)", names[i], raw);
        }
    }
    ESP_ERROR_CHECK(adc_oneshot_del_unit(unit));
    ESP_LOGW(TAG, "UNVERIFIED battery capacity, charging and solar operation");
}

static bool at(const char *command, unsigned timeout_ms, bool log_response)
{
    uart_flush_input(MODEM_UART);
    uart_write_bytes(MODEM_UART, command, strlen(command));
    uart_write_bytes(MODEM_UART, "\r\n", 2);
    size_t used = 0;
    response[0] = 0;
    int64_t deadline = esp_timer_get_time() + (int64_t)timeout_ms * 1000;
    while (esp_timer_get_time() < deadline && used < sizeof(response) - 1) {
        int got = uart_read_bytes(MODEM_UART, response + used, sizeof(response) - used - 1, pdMS_TO_TICKS(100));
        if (got > 0) {
            used += got;
            response[used] = 0;
            if (strstr(response, "\r\nOK\r\n") || strstr(response, "ERROR")) break;
        }
    }
    if (log_response) ESP_LOGI(TAG, "%s => %s", command, used ? response : "TIMEOUT");
    return strstr(response, "\r\nOK\r\n") != NULL;
}

static bool probe_modem(void)
{
    const int baudrates[] = {115200, 9600, 57600, 38400, 19200};
    for (unsigned i = 0; i < sizeof(baudrates) / sizeof(baudrates[0]); ++i) {
        ESP_ERROR_CHECK(uart_set_baudrate(MODEM_UART, baudrates[i]));
        for (unsigned attempt = 0; attempt < 2; ++attempt) {
            if (at("AT", 500, false)) {
                ESP_LOGI(TAG, "Modem UART baud=%d", baudrates[i]);
                return true;
            }
        }
    }
    return false;
}

static void modem_test(void)
{
    uart_config_t config = {
        .baud_rate = 115200, .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE, .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE, .source_clk = UART_SCLK_DEFAULT,
    };
    ESP_ERROR_CHECK(uart_driver_install(MODEM_UART, 4096, 0, 0, NULL, 0));
    ESP_ERROR_CHECK(uart_param_config(MODEM_UART, &config));
    ESP_ERROR_CHECK(uart_set_pin(MODEM_UART, 27, 26, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));
    ESP_ERROR_CHECK(gpio_set_direction(GPIO_NUM_25, GPIO_MODE_OUTPUT));
    ESP_ERROR_CHECK(gpio_set_level(GPIO_NUM_25, 0));
    bool alive = probe_modem();
    if (!alive) {
        ESP_LOGI(TAG, "Modem silent; applying one PWRKEY pulse on GPIO4");
        ESP_ERROR_CHECK(gpio_set_level(GPIO_NUM_4, 0));
        ESP_ERROR_CHECK(gpio_set_direction(GPIO_NUM_4, GPIO_MODE_OUTPUT));
        ESP_ERROR_CHECK(gpio_set_level(GPIO_NUM_4, 1));
        vTaskDelay(pdMS_TO_TICKS(1200));
        ESP_ERROR_CHECK(gpio_set_level(GPIO_NUM_4, 0));
        for (unsigned i = 0; i < 5 && !alive; ++i) {
            vTaskDelay(pdMS_TO_TICKS(2000));
            alive = probe_modem();
        }
    }
    if (!check("modem AT response", alive ? ESP_OK : ESP_ERR_TIMEOUT)) return;
    at("ATE0", 1000, false);
    at("AT+CMEE=2", 1000, false);
    at("AT+GMM", 2000, true);
    at("AT+GMR", 2000, true);
    bool sim_ready = at("AT+CPIN?", 2000, true) && strstr(response, "+CPIN: READY");
    ESP_LOGI(TAG, "SIM=%s", sim_ready ? "READY" : "UNVERIFIED: absent, locked or unavailable");
    at("AT+CFUN?", 2000, true);
    at("AT+CSQ", 2000, true);
    at("AT+CEREG?", 2000, true);
    at("AT+CREG?", 2000, true);
    ESP_LOGW(TAG, "UNVERIFIED cellular data transfer: APN/data session not configured");
    bool antenna = at("AT+CGPIO=0,48,1,1", 2000, true);
    check("GNSS antenna power command", antenna ? ESP_OK : ESP_FAIL);
    bool gnss = at("AT+CGNSPWR=1", 2000, true);
    check("GNSS receiver enable", gnss ? ESP_OK : ESP_FAIL);
    bool fix = false;
    unsigned gnss_replies = 0;
    at("AT+CGNSPWR?", 2000, true);
    if (gnss && antenna) {
        int64_t started = esp_timer_get_time();
        while (esp_timer_get_time() - started < (int64_t)CONFIG_DIAG_GNSS_SECONDS * 1000000) {
            if (at("AT+CGNSINF", 2000, false)) {
                char *start = strstr(response, "+CGNSINF:");
                char *fields[21];
                size_t count = start ? gnss_split_fields(start, fields, 21) : 0;
                if (count >= 19 && (!strcmp(fields[0], "0") || !strcmp(fields[0], "1"))
                    && (!strcmp(fields[1], "0") || !strcmp(fields[1], "1"))) {
                    ++gnss_replies;
                    fix |= !strcmp(fields[0], "1") && !strcmp(fields[1], "1");
                    if (!strcmp(fields[1], "1") && *fields[3] && *fields[4]) {
                        ESP_LOGI(TAG, "GNSS position latitude=%s longitude=%s utc=%s altitude=%s_m",
                                 fields[3], fields[4], fields[2], fields[5]);
                    }
                    for (size_t j = 0; j < count; ++j) {
                        if (!*fields[j]) fields[j] = "n/a";
                    }
                    ESP_LOGI(TAG, "GNSS elapsed=%" PRIi64 "s running=%s fix=%s view=%s used=%s cn0_max=%s_dBHz hdop=%s pdop=%s vdop=%s",
                             (esp_timer_get_time() - started) / 1000000,
                             fields[0], fields[1], fields[14], fields[15], fields[18], fields[10], fields[11], fields[12]);
                } else {
                    ESP_LOGW(TAG, "GNSS status format not recognized; fields=%u", (unsigned)count);
                }
            } else {
                ESP_LOGW(TAG, "GNSS status query failed: %s", strstr(response, "ERROR") ? "modem returned ERROR" : "timeout or incomplete reply");
            }
            vTaskDelay(pdMS_TO_TICKS(10000));
        }
    }
    check("GNSS status replies", gnss_replies ? ESP_OK : ESP_FAIL);
    if (fix) ESP_LOGI(TAG, "PASS GNSS position fix");
    else ESP_LOGW(TAG, "UNVERIFIED GNSS fix: requires satellite reception, preferably outdoors");
    check("GNSS receiver shutdown", at("AT+CGNSPWR=0", 2000, false) ? ESP_OK : ESP_FAIL);
    check("GNSS antenna power off", at("AT+CGPIO=0,48,1,0", 2000, false) ? ESP_OK : ESP_FAIL);
}

void app_main(void)
{
    ESP_LOGI(TAG, "START LilyGO T-SIM7000G board diagnostics v0.2.1");
    memory_test();
    gpio_set_level(GPIO_NUM_12, 1);
    gpio_set_direction(GPIO_NUM_12, GPIO_MODE_OUTPUT);
    for (unsigned i = 0; i < 6; ++i) {
        gpio_set_level(GPIO_NUM_12, i % 2);
        vTaskDelay(pdMS_TO_TICKS(200));
    }
    ESP_LOGI(TAG, "LED GPIO12 toggled; optical verification required");
    wifi_test();
    bluetooth_test();
#ifdef CONFIG_DIAG_TEST_SD
    sd_test();
#else
    ESP_LOGW(TAG, "SKIP microSD test disabled in build configuration");
#endif
    adc_test();
    modem_test();
    check("heap integrity", heap_caps_check_integrity_all(true) ? ESP_OK : ESP_FAIL);
    ESP_LOGI(TAG, "COMPLETE failures=%u; UNVERIFIED items are not passes", failures);
    for (;;) {
        ESP_LOGI(TAG, "HEARTBEAT uptime=%" PRIi64 "s free_internal=%u failures=%u",
                 esp_timer_get_time() / 1000000,
                 (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL), failures);
        vTaskDelay(pdMS_TO_TICKS(10000));
    }
}
