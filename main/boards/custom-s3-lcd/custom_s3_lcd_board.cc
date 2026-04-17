#include "wifi_board.h"
#include "codecs/no_audio_codec.h"
#include "display/lcd_display.h"
#include "application.h"
#include "button.h"
#include "config.h"

#include <esp_log.h>
#include <esp_lcd_panel_vendor.h>
#include <esp_lcd_panel_io.h>
#include <driver/spi_common.h>
#include <freertos/task.h>

#define TAG "CustomS3Lcd"

class CustomS3LcdBoard : public WifiBoard {
private:
    Button boot_button_;
    LcdDisplay* display_;

    void InitializeSpi() {
        spi_bus_config_t buscfg = {};
        buscfg.mosi_io_num = DISPLAY_MOSI_PIN;
        buscfg.miso_io_num = GPIO_NUM_NC;
        buscfg.sclk_io_num = DISPLAY_CLK_PIN;
        buscfg.quadwp_io_num = GPIO_NUM_NC;
        buscfg.quadhd_io_num = GPIO_NUM_NC;
        buscfg.max_transfer_sz = DISPLAY_WIDTH * DISPLAY_HEIGHT * sizeof(uint16_t);
        ESP_ERROR_CHECK(spi_bus_initialize(SPI3_HOST, &buscfg, SPI_DMA_CH_AUTO));
    }

    void InitializeButtons() {
        boot_button_.OnClick([this]() {
            auto& app = Application::GetInstance();
            if (app.GetDeviceState() == kDeviceStateStarting) {
                EnterWifiConfigMode();
                return;
            }
            app.ToggleChatState();
        });
    }

    // ST7735S-specific init commands from working reference project
    // Must be called AFTER esp_lcd_panel_init() (which sends SLPOUT, MADCTL, COLMOD)
    // These commands configure power, framing, and gamma for ST7735S
    void St7735sVendorInit(esp_lcd_panel_io_handle_t io) {
        // FRMCTR1: In Normal mode (Frame Rate Control)
        esp_lcd_panel_io_tx_param(io, 0xB1, (uint8_t[]){0x00, 0x2C, 0x2B}, 3);
        // FRMCTR2: In Idle mode
        esp_lcd_panel_io_tx_param(io, 0xB2, (uint8_t[]){0x00, 0x01, 0x01}, 3);
        // FRMCTR3: In Partial mode + Full color
        esp_lcd_panel_io_tx_param(io, 0xB3, (uint8_t[]){0x00, 0x01, 0x01, 0x00, 0x01, 0x01}, 6);
        // INVCTR: Dot inversion
        esp_lcd_panel_io_tx_param(io, 0xB4, (uint8_t[]){0x03}, 1);
        // PWCTR1: VRH[4:0], SAP[2:0], PON, DT[1:0]
        esp_lcd_panel_io_tx_param(io, 0xC0, (uint8_t[]){0xA2, 0x02, 0x84}, 3);
        // PWCTR2: VGH25, VGL, VGSEL
        esp_lcd_panel_io_tx_param(io, 0xC1, (uint8_t[]){0x02}, 1);
        // PWCTR3: OpAmp current in normal mode
        esp_lcd_panel_io_tx_param(io, 0xC2, (uint8_t[]){0x0A, 0x00}, 2);
        // PWCTR4: OpAmp current in Idle mode
        esp_lcd_panel_io_tx_param(io, 0xC3, (uint8_t[]){0x8A, 0x2A}, 2);
        // PWCTR5: OpAmp current in Partial mode + Full color
        esp_lcd_panel_io_tx_param(io, 0xC4, (uint8_t[]){0x8A, 0xEE}, 2);
        // VMCTR1: VCOM setting
        esp_lcd_panel_io_tx_param(io, 0xC5, (uint8_t[]){0x09}, 1);
        // VCOM offset
        esp_lcd_panel_io_tx_param(io, 0xC7, (uint8_t[]){0x10}, 1);
        // Display Inversion ON
        esp_lcd_panel_io_tx_param(io, 0x20, NULL, 0);
        // GMCTRP1: Gamma for positive polarity
        esp_lcd_panel_io_tx_param(io, 0xE0, (uint8_t[]){
            0x0C, 0x1C, 0x1B, 0x1A, 0x2F, 0x28, 0x20, 0x24,
            0x23, 0x22, 0x2A, 0x36, 0x00, 0x05, 0x00, 0x10
        }, 16);
        // GMCTRN1: Gamma for negative polarity
        esp_lcd_panel_io_tx_param(io, 0xE1, (uint8_t[]){
            0x0C, 0x1A, 0x1A, 0x1A, 0x2E, 0x27, 0x21, 0x24,
            0x24, 0x22, 0x2A, 0x35, 0x00, 0x05, 0x00, 0x10
        }, 16);
        // TE line ON (tearing effect)
        esp_lcd_panel_io_tx_param(io, 0x35, (uint8_t[]){0x00}, 1);
    }

    void InitializeDisplay() {
        esp_lcd_panel_io_handle_t panel_io = nullptr;
        esp_lcd_panel_handle_t panel = nullptr;

        ESP_LOGD(TAG, "Install panel IO");
        esp_lcd_panel_io_spi_config_t io_config = {};
        io_config.cs_gpio_num = DISPLAY_CS_PIN;
        io_config.dc_gpio_num = DISPLAY_DC_PIN;
        io_config.spi_mode = 0;
        io_config.pclk_hz = 40 * 1000 * 1000;
        io_config.trans_queue_depth = 10;
        io_config.lcd_cmd_bits = 8;
        io_config.lcd_param_bits = 8;
        ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi(SPI3_HOST, &io_config, &panel_io));

        ESP_LOGD(TAG, "Install LCD driver");
        esp_lcd_panel_dev_config_t panel_config = {};
        panel_config.reset_gpio_num = DISPLAY_RST_PIN;
        panel_config.rgb_ele_order = DISPLAY_RGB_ORDER;
        panel_config.bits_per_pixel = 16;
        ESP_ERROR_CHECK(esp_lcd_new_panel_st7789(panel_io, &panel_config, &panel));

        esp_lcd_panel_reset(panel);

        // ST7789 driver's init sends: SLPOUT(0x11) + delay100ms + MADCTL(0x36) + COLMOD(0x3A) + RAMCTRL(0xB0)
        // For ST7735S, SLPOUT needs 120ms and additional vendor commands are required
        esp_lcd_panel_init(panel);

        // Extra delay after sleep out for ST7735S
        vTaskDelay(pdMS_TO_TICKS(120));

        // Send ST7735S-specific vendor init commands (power, frame rate, gamma)
        ESP_LOGD(TAG, "Sending ST7735S vendor init commands");
        St7735sVendorInit(panel_io);

        esp_lcd_panel_invert_color(panel, DISPLAY_INVERT_COLOR);
        esp_lcd_panel_swap_xy(panel, DISPLAY_SWAP_XY);
        esp_lcd_panel_mirror(panel, DISPLAY_MIRROR_X, DISPLAY_MIRROR_Y);

        display_ = new SpiLcdDisplay(panel_io, panel,
            DISPLAY_WIDTH, DISPLAY_HEIGHT, DISPLAY_OFFSET_X, DISPLAY_OFFSET_Y,
            DISPLAY_MIRROR_X, DISPLAY_MIRROR_Y, DISPLAY_SWAP_XY);
    }

public:
    CustomS3LcdBoard() : boot_button_(BOOT_BUTTON_GPIO) {
        InitializeSpi();
        InitializeDisplay();
        InitializeButtons();
    }

    virtual AudioCodec* GetAudioCodec() override {
        static NoAudioCodecSimplex audio_codec(
            AUDIO_INPUT_SAMPLE_RATE, AUDIO_OUTPUT_SAMPLE_RATE,
            AUDIO_I2S_SPK_GPIO_BCLK, AUDIO_I2S_SPK_GPIO_LRCK, AUDIO_I2S_SPK_GPIO_DOUT,
            AUDIO_I2S_MIC_GPIO_SCK, AUDIO_I2S_MIC_GPIO_WS, AUDIO_I2S_MIC_GPIO_DIN
        );
        return &audio_codec;
    }

    virtual Display* GetDisplay() override {
        return display_;
    }
};

DECLARE_BOARD(CustomS3LcdBoard)
