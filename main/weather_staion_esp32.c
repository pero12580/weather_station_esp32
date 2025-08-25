#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/i2c.h"
#include "driver/gpio.h"
#include "driver/adc.h"
#include "esp_log.h"

#include "esp_wifi.h"
#include "esp_event.h"
#include "nvs_flash.h"
#include "esp_netif.h"
#include "esp_http_server.h"


// ================== I2C postavke ==================
#define I2C_MASTER_SCL_IO   5
#define I2C_MASTER_SDA_IO   4
#define I2C_PORT_NUM        I2C_NUM_0
#define I2C_FREQ_HZ         400000

#define OLED_ADDR           0x3C
#define BME280_ADDR         0x76  


#define LDR_ADC_CHANNEL     ADC1_CHANNEL_6  // GPIO6
#define LDR_DIGITAL_PIN     GPIO_NUM_10      // GPIO10 za DO izlaz

#define WIFI_SSID "WIFI-esp32_projekt"
#define WIFI_PASS "12345678"

static void wifi_init_softap(void) {
    esp_netif_init();
    esp_event_loop_create_default();
    esp_netif_create_default_wifi_ap();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    wifi_config_t wifi_config = {
        .ap = {
            .ssid = WIFI_SSID,
            .ssid_len = strlen(WIFI_SSID),
            .channel = 1,
            .password = WIFI_PASS,
            .max_connection = 4,
            .authmode = WIFI_AUTH_WPA_WPA2_PSK
        },
    };

    if (strlen(WIFI_PASS) == 0) {
        wifi_config.ap.authmode = WIFI_AUTH_OPEN;
    }

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());

    printf("Wi-Fi pokrenut... SSID:%s password:%s\n", WIFI_SSID, WIFI_PASS);
}

extern float last_temp, last_press, last_hum;
extern int last_l_analog, last_l_digital;

static esp_err_t root_get_handler(httpd_req_t *req) {
    char resp[512];
    snprintf(resp, sizeof(resp),
        "<!DOCTYPE html><html>"
        "<head><meta charset=\"utf-8\"><title>ESP32C6 Weather</title></head>"
        "<body style=\"font-family:sans-serif;\">"
        "<h2>ESP32C6 Weather Station</h2>"
        "<p>Temperature: %.2f &deg;C</p>"
        "<p>Pressure: %.2f hPa</p>"
        "<p>Humidity: %.2f %%</p>"
        "<p>Light Analog: %d </p>"
        "<p>Light Digital: %d </p>"
        "</body></html>",
        last_temp, last_press, last_hum, last_l_analog, last_l_digital
    );

    httpd_resp_send(req, resp, HTTPD_RESP_USE_STRLEN);
    return ESP_OK;
}

static const httpd_uri_t root = {
    .uri       = "/",
    .method    = HTTP_GET,
    .handler   = root_get_handler,
    .user_ctx  = NULL
};

static httpd_handle_t start_webserver(void) {
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    httpd_handle_t server = NULL;

    if (httpd_start(&server, &config) == ESP_OK) {
        httpd_register_uri_handler(server, &root);
    }
    return server;
}



// ================== FONT ==================
static const uint8_t font5x8[][5] = {
    [32] = {0x00,0x00,0x00,0x00,0x00}, // space
    [33] = {0x00,0x00,0x5F,0x00,0x00}, // !
    [34] = {0x00,0x07,0x00,0x07,0x00}, // "
    [35] = {0x14,0x7F,0x14,0x7F,0x14}, // #
    [36] = {0x24,0x2A,0x7F,0x2A,0x12}, // $
    [37] = {0x62,0x64,0x08,0x13,0x23}, // %
    [38] = {0x36,0x49,0x55,0x22,0x50}, // &
    [39] = {0x00,0x05,0x03,0x00,0x00}, // '
    [40] = {0x00,0x1C,0x22,0x41,0x00}, // (
    [41] = {0x00,0x41,0x22,0x1C,0x00}, // )
    [42] = {0x14,0x08,0x3E,0x08,0x14}, // *
    [43] = {0x08,0x08,0x3E,0x08,0x08}, // +
    [44] = {0x00,0x50,0x30,0x00,0x00}, // ,
    [45] = {0x08,0x08,0x08,0x08,0x08}, // -
    [46] = {0x00,0x60,0x60,0x00,0x00}, // .
    [47] = {0x20,0x10,0x08,0x04,0x02}, // /
    [48] = {0x3E,0x51,0x49,0x45,0x3E}, // 0
    [49] = {0x00,0x42,0x7F,0x40,0x00}, // 1
    [50] = {0x42,0x61,0x51,0x49,0x46}, // 2
    [51] = {0x21,0x41,0x45,0x4B,0x31}, // 3
    [52] = {0x18,0x14,0x12,0x7F,0x10}, // 4
    [53] = {0x27,0x45,0x45,0x45,0x39}, // 5
    [54] = {0x3C,0x4A,0x49,0x49,0x30}, // 6
    [55] = {0x01,0x71,0x09,0x05,0x03}, // 7
    [56] = {0x36,0x49,0x49,0x49,0x36}, // 8
    [57] = {0x06,0x49,0x49,0x29,0x1E}, // 9
    [58] = {0x00,0x36,0x36,0x00,0x00}, // :
    [59] = {0x00,0x56,0x36,0x00,0x00}, // ;
    [60] = {0x08,0x14,0x22,0x41,0x00}, // <
    [61] = {0x14,0x14,0x14,0x14,0x14}, // =
    [62] = {0x00,0x41,0x22,0x14,0x08}, // >
    [63] = {0x02,0x01,0x51,0x09,0x06}, // ?
    [64] = {0x32,0x49,0x79,0x41,0x3E}, // @
    [65] = {0x7E,0x11,0x11,0x11,0x7E}, // A
    [66] = {0x7F,0x49,0x49,0x49,0x36}, // B
    [67] = {0x3E,0x41,0x41,0x41,0x22}, // C
    [68] = {0x7F,0x41,0x41,0x22,0x1C}, // D
    [69] = {0x7F,0x49,0x49,0x49,0x41}, // E
    [70] = {0x7F,0x09,0x09,0x09,0x01}, // F
    [71] = {0x3E,0x41,0x49,0x49,0x7A}, // G
    [72] = {0x7F,0x08,0x08,0x08,0x7F}, // H
    [73] = {0x00,0x41,0x7F,0x41,0x00}, // I
    [74] = {0x20,0x40,0x41,0x3F,0x01}, // J
    [75] = {0x7F,0x08,0x14,0x22,0x41}, // K
    [76] = {0x7F,0x40,0x40,0x40,0x40}, // L
    [77] = {0x7F,0x02,0x0C,0x02,0x7F}, // M
    [78] = {0x7F,0x04,0x08,0x10,0x7F}, // N
    [79] = {0x3E,0x41,0x41,0x41,0x3E}, // O
    [80] = {0x7F,0x09,0x09,0x09,0x06}, // P
    [81] = {0x3E,0x41,0x51,0x21,0x5E}, // Q
    [82] = {0x7F,0x09,0x19,0x29,0x46}, // R
    [83] = {0x46,0x49,0x49,0x49,0x31}, // S
    [84] = {0x01,0x01,0x7F,0x01,0x01}, // T
    [85] = {0x3F,0x40,0x40,0x40,0x3F}, // U
    [86] = {0x1F,0x20,0x40,0x20,0x1F}, // V
    [87] = {0x3F,0x40,0x38,0x40,0x3F}, // W
    [88] = {0x63,0x14,0x08,0x14,0x63}, // X
    [89] = {0x07,0x08,0x70,0x08,0x07}, // Y
    [90] = {0x61,0x51,0x49,0x45,0x43}, // Z
    [91] = {0x00,0x7F,0x41,0x41,0x00}, // [
    [92] = {0x02,0x04,0x08,0x10,0x20}, // backslash
    [93] = {0x00,0x41,0x41,0x7F,0x00}, // ]
    [94] = {0x04,0x02,0x01,0x02,0x04}, // ^
    [95] = {0x40,0x40,0x40,0x40,0x40}, // _
    [96] = {0x00,0x01,0x02,0x04,0x00}, // `
    [97] = {0x20,0x54,0x54,0x54,0x78}, // a
    [98] = {0x7F,0x48,0x44,0x44,0x38}, // b
    [99] = {0x38,0x44,0x44,0x44,0x20}, // c
    [100] = {0x38,0x44,0x44,0x48,0x7F}, // d
    [101] = {0x38,0x54,0x54,0x54,0x18}, // e
    [102] = {0x08,0x7E,0x09,0x01,0x02}, // f
    [103] = {0x0C,0x52,0x52,0x52,0x3E}, // g
    [104] = {0x7F,0x08,0x04,0x04,0x78}, // h
    [105] = {0x00,0x44,0x7D,0x40,0x00}, // i
    [106] = {0x20,0x40,0x44,0x3D,0x00}, // j
    [107] = {0x7F,0x10,0x28,0x44,0x00}, // k
    [108] = {0x00,0x41,0x7F,0x40,0x00}, // l
    [109] = {0x7C,0x04,0x18,0x04,0x78}, // m
    [110] = {0x7C,0x08,0x04,0x04,0x78}, // n
    [111] = {0x38,0x44,0x44,0x44,0x38}, // o
    [112] = {0x7C,0x14,0x14,0x14,0x08}, // p
    [113] = {0x08,0x14,0x14,0x18,0x7C}, // q
    [114] = {0x7C,0x08,0x04,0x04,0x08}, // r
    [115] = {0x48,0x54,0x54,0x54,0x20}, // s
    [116] = {0x04,0x3F,0x44,0x40,0x20}, // t
    [117] = {0x3C,0x40,0x40,0x20,0x7C}, // u
    [118] = {0x1C,0x20,0x40,0x20,0x1C}, // v
    [119] = {0x3C,0x40,0x30,0x40,0x3C}, // w
    [120] = {0x44,0x28,0x10,0x28,0x44}, // x
    [121] = {0x0C,0x50,0x50,0x50,0x3C}, // y
    [122] = {0x44,0x64,0x54,0x4C,0x44}, // z
    [176] = {0x06,0x09,0x09,0x06,0x00}, // °
};

// ================== OLED funkcije ==================
static void oled_cmd(uint8_t cmd) {
    uint8_t buf[2] = {0x00, cmd};
    i2c_master_write_to_device(I2C_PORT_NUM, OLED_ADDR, buf, 2, 1000/portTICK_PERIOD_MS);
}

static void oled_data(const uint8_t *data, size_t len) {
    uint8_t buf[len+1];
    buf[0] = 0x40; // data prefix
    memcpy(&buf[1], data, len);
    i2c_master_write_to_device(I2C_PORT_NUM, OLED_ADDR, buf, len+1, 1000/portTICK_PERIOD_MS);
}

static void oled_init() {
    oled_cmd(0xAE); // display off
    oled_cmd(0x20); oled_cmd(0x00); // horizontal addressing
    oled_cmd(0xB0);
    oled_cmd(0xC8);
    oled_cmd(0x00);
    oled_cmd(0x10);
    oled_cmd(0x40);
    oled_cmd(0x81); oled_cmd(0x7F);
    oled_cmd(0xA1);
    oled_cmd(0xA6);
    oled_cmd(0xA8); oled_cmd(0x3F);
    oled_cmd(0xA4);
    oled_cmd(0xD3); oled_cmd(0x00);
    oled_cmd(0xD5); oled_cmd(0x80);
    oled_cmd(0xD9); oled_cmd(0xF1);
    oled_cmd(0xDA); oled_cmd(0x12);
    oled_cmd(0xDB); oled_cmd(0x40);
    oled_cmd(0x8D); oled_cmd(0x14);
    oled_cmd(0xAF); // display on
}

static void oled_set_cursor(uint8_t page, uint8_t col) {
    oled_cmd(0xB0 + page);
    oled_cmd(0x00 + (col & 0x0F));
    oled_cmd(0x10 + ((col >> 4) & 0x0F));
}

static void oled_print(const char *str) {
    while(*str) {
        uint8_t c = (uint8_t)(*str++);
        oled_data(font5x8[c], 5);
        oled_data((uint8_t[]){0x00}, 1); // razmak
    }
}

// ================== FONT 5x8 ==================
// (samo dio, ASCII 32-127 + ° i %)
// Basic ASCII 5x8 font (samo 32-127)
// 5x8 ASCII font za OLED (32-127 + ° i %)


// ================== BME280 kalibracija ==================
typedef struct {
    uint16_t dig_T1; int16_t dig_T2, dig_T3;
    uint16_t dig_P1; int16_t dig_P2, dig_P3, dig_P4, dig_P5, dig_P6, dig_P7, dig_P8, dig_P9;
    uint8_t dig_H1; int16_t dig_H2; uint8_t dig_H3; int16_t dig_H4, dig_H5; int8_t dig_H6;
} bme280_calib_data;

static bme280_calib_data calib;
static int32_t t_fine;

// I2C write/read helpers
static void bme280_write(uint8_t reg, uint8_t val) {
    uint8_t buf[2] = {reg, val};
    i2c_master_write_to_device(I2C_PORT_NUM, BME280_ADDR, buf, 2, 1000/portTICK_PERIOD_MS);
}
static void bme280_read(uint8_t reg, uint8_t *data, size_t len) {
    i2c_master_write_read_device(I2C_PORT_NUM, BME280_ADDR, &reg, 1, data, len, 1000/portTICK_PERIOD_MS);
}
static uint16_t read16_LE(uint8_t reg) {
    uint8_t d[2]; 
    bme280_read(reg,d,2); 
    return d[0]|(d[1]<<8);
}
static int16_t readS16_LE(uint8_t reg) {
    return (int16_t)read16_LE(reg);
}

static void bme280_read_calib() {
    calib.dig_T1 = read16_LE(0x88); calib.dig_T2 = readS16_LE(0x8A); calib.dig_T3 = readS16_LE(0x8C);
    calib.dig_P1 = read16_LE(0x8E); calib.dig_P2 = readS16_LE(0x90); calib.dig_P3 = readS16_LE(0x92);
    calib.dig_P4 = readS16_LE(0x94); calib.dig_P5 = readS16_LE(0x96); calib.dig_P6 = readS16_LE(0x98);
    calib.dig_P7 = readS16_LE(0x9A); calib.dig_P8 = readS16_LE(0x9C); calib.dig_P9 = readS16_LE(0x9E);
    uint8_t d; bme280_read(0xA1,&d,1); calib.dig_H1 = d;
    calib.dig_H2 = readS16_LE(0xE1); bme280_read(0xE3,&d,1); calib.dig_H3 = d;
    uint8_t e4,e5,e6; bme280_read(0xE4,&e4,1); bme280_read(0xE5,&e5,1); bme280_read(0xE6,&e6,1);
    calib.dig_H4 = (int16_t)((e4<<4)|(e5&0x0F)); calib.dig_H5 = (int16_t)((e6<<4)|(e5>>4));
    bme280_read(0xE7,(uint8_t*)&calib.dig_H6,1);
}

static void bme280_init() {
    bme280_write(0xE0,0xB6); vTaskDelay(pdMS_TO_TICKS(300));
    bme280_read_calib();
    bme280_write(0xF2,0x01); // hum oversample x1
    bme280_write(0xF4,0x27); // temp+press oversample x1, normal mode
    bme280_write(0xF5,0xA0); // standby 1000ms
}

// formule za kompenzaciju
static float bme280_read_temperature(int32_t adc_T) {
    int32_t var1, var2;
    var1 = ((((adc_T>>3)-((int32_t)calib.dig_T1<<1)))*((int32_t)calib.dig_T2))>>11;
    var2 = (((((adc_T>>4)-(int32_t)calib.dig_T1)*((adc_T>>4)-(int32_t)calib.dig_T1))>>12)*
           (int32_t)calib.dig_T3)>>14;
    t_fine = var1+var2;
    return ((t_fine * 5 + 128) >> 8) / 100.0f;

}
static float bme280_read_pressure(int32_t adc_P) {
    int64_t var1,var2,p;
    var1=((int64_t)t_fine)-128000;
    var2=var1*var1*(int64_t)calib.dig_P6;
    var2=var2+((var1*(int64_t)calib.dig_P5)<<17);
    var2=var2+(((int64_t)calib.dig_P4)<<35);
    var1=((var1*var1*(int64_t)calib.dig_P3)>>8)+((var1*(int64_t)calib.dig_P2)<<12);
    var1=(((((int64_t)1)<<47)+var1))*((int64_t)calib.dig_P1)>>33;
    if(var1==0) return 0;
    p=1048576-adc_P;
    p=((p<<31)-var2)*3125/var1;
    var1=((int64_t)calib.dig_P9*(p>>13)*(p>>13))>>25;
    var2=((int64_t)calib.dig_P8*p)>>19;
    p=((p+var1+var2)>>8)+(((int64_t)calib.dig_P7)<<4);
    return (float)p/256.0f/100.0f;
}
static float bme280_read_humidity(int32_t adc_H) {
    int32_t v_x1 = (t_fine - ((int32_t)76800));
    v_x1 = (((((adc_H << 14) - (((int32_t)calib.dig_H4) << 20)
            - (((int32_t)calib.dig_H5) * v_x1)) + ((int32_t)16384)) >> 15)
            * (((((((v_x1 * ((int32_t)calib.dig_H6)) >> 10)
            * (((v_x1 * ((int32_t)calib.dig_H3)) >> 11) + ((int32_t)32768))) >> 10)
            + ((int32_t)2097152)) * ((int32_t)calib.dig_H2) + 8192) >> 14));
    v_x1 = (v_x1 - (((((v_x1 >> 15) * (v_x1 >> 15)) >> 7)
            * ((int32_t)calib.dig_H1)) >> 4));
    v_x1 = (v_x1 < 0 ? 0 : v_x1);
    v_x1 = (v_x1 > 419430400 ? 419430400 : v_x1);
    return (float)(v_x1 >> 12) / 1024.0f;
}

static void bme280_read_values(float *t,float *p,float *h) {
    uint8_t data[8]; bme280_read(0xF7,data,8);
    int32_t adc_P=(int32_t)(data[0]<<12|data[1]<<4|data[2]>>4);
    int32_t adc_T=(int32_t)(data[3]<<12|data[4]<<4|data[5]>>4);
    int32_t adc_H=(int32_t)(data[6]<<8|data[7]);
    *t=bme280_read_temperature(adc_T);
    *p=bme280_read_pressure(adc_P);
    *h=bme280_read_humidity(adc_H);
}

// ================== MAIN ==================
float last_temp = 0, last_press = 0, last_hum = 0;
int last_l_analog = 0, last_l_digital = 0;

void app_main(void) {
    i2c_config_t conf = {
        .mode = I2C_MODE_MASTER,
        .sda_io_num = I2C_MASTER_SDA_IO,
        .scl_io_num = I2C_MASTER_SCL_IO,
        .sda_pullup_en = GPIO_PULLUP_ENABLE,
        .scl_pullup_en = GPIO_PULLUP_ENABLE,
        .master.clk_speed = I2C_FREQ_HZ,
    };
    i2c_param_config(I2C_PORT_NUM,&conf);
    i2c_driver_install(I2C_PORT_NUM,I2C_MODE_MASTER,0,0,0);

    oled_init();
    bme280_init();

    adc1_config_width(ADC_WIDTH_BIT_12);
    adc1_config_channel_atten(LDR_ADC_CHANNEL, ADC_ATTEN_DB_11);

    // Inicijalizacija digitalnog pina za DO
    gpio_set_direction(LDR_DIGITAL_PIN, GPIO_MODE_INPUT);

    // inicijalizacija NVS (potrebno za Wi-Fi driver)
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    // Wi-Fi AP start
    wifi_init_softap();

    // start HTTP server
    start_webserver();

    float t,p,h;
    char buf[32];

    while(1) {
        
        bme280_read_values(&t,&p,&h);

        // Citanje analogne vrijednosti (0-4095)
        int analog_value = 4095 - adc1_get_raw(LDR_ADC_CHANNEL);

        // Citanje digitalnog izlaza (HIGH/LOW)
        int digital_value = 1 - gpio_get_level(LDR_DIGITAL_PIN);

        last_temp = t;
        last_press = p;
        last_hum = h;
        last_l_analog = analog_value;
        last_l_digital = digital_value;

        // clear screen
        for(int page=0;page<8;page++){ oled_set_cursor(page,0); for(int i=0;i<128;i++) oled_data((uint8_t[]){0x00},1); }

        oled_set_cursor(0,0);
        snprintf(buf,sizeof(buf),"Temp: %.2f",t);
        oled_print(buf); oled_data(font5x8[176],5); oled_print("C");

        oled_set_cursor(2,0);
        snprintf(buf,sizeof(buf),"Press: %.2f hPa",p);
        oled_print(buf);

        oled_set_cursor(4,0);
        snprintf(buf,sizeof(buf),"Hum: %.2f",h);
        oled_print(buf); oled_print("%");

        oled_set_cursor(6,0);
        snprintf(buf,sizeof(buf),"Light Analog = %d",analog_value);
        oled_print(buf);

        oled_set_cursor(7,0);
        snprintf(buf,sizeof(buf),"Light Digital = %d",digital_value);
        oled_print(buf);

        vTaskDelay(pdMS_TO_TICKS(2000));
    }
}
