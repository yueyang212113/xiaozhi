#ifndef _BOARD_CONFIG_H_
#define _BOARD_CONFIG_H_

#include <driver/gpio.h>

// Audio sample rates
#define AUDIO_INPUT_SAMPLE_RATE  16000
#define AUDIO_OUTPUT_SAMPLE_RATE 24000

// INMP441 microphone (I2S input, connected via J2 header)
#define AUDIO_I2S_MIC_GPIO_SCK   GPIO_NUM_33
#define AUDIO_I2S_MIC_GPIO_WS    GPIO_NUM_34
#define AUDIO_I2S_MIC_GPIO_DIN   GPIO_NUM_35

// MAX98357A amplifier (I2S output, connected via J2 header)
#define AUDIO_I2S_SPK_GPIO_BCLK  GPIO_NUM_36
#define AUDIO_I2S_SPK_GPIO_LRCK  GPIO_NUM_37
#define AUDIO_I2S_SPK_GPIO_DOUT  GPIO_NUM_38

// ST7735S 1.77" TFT LCD (SPI interface)
#define DISPLAY_MOSI_PIN         GPIO_NUM_17
#define DISPLAY_CLK_PIN          GPIO_NUM_18
#define DISPLAY_DC_PIN           GPIO_NUM_16
#define DISPLAY_CS_PIN           GPIO_NUM_21
#define DISPLAY_RST_PIN          GPIO_NUM_15
#define DISPLAY_BACKLIGHT_PIN    GPIO_NUM_NC
#define DISPLAY_WIDTH            128
#define DISPLAY_HEIGHT           160
#define DISPLAY_MIRROR_X         true
#define DISPLAY_MIRROR_Y         true
#define DISPLAY_SWAP_XY          false
#define DISPLAY_INVERT_COLOR     false
#define DISPLAY_OFFSET_X         0
#define DISPLAY_OFFSET_Y         0
#define DISPLAY_RGB_ORDER        LCD_RGB_ELEMENT_ORDER_BGR
#define DISPLAY_BACKLIGHT_OUTPUT_INVERT false

// Buttons
#define BOOT_BUTTON_GPIO         GPIO_NUM_0

#endif // _BOARD_CONFIG_H_
