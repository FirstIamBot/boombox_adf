/*
 * ESPRESSIF MIT License
 *
 * Copyright (c) 2020 <ESPRESSIF SYSTEMS (SHANGHAI) CO., LTD>
 *
 * Permission is hereby granted for use on all ESPRESSIF SYSTEMS products, in which case,
 * it is free of charge, to any person obtaining a copy of this software and associated
 * documentation files (the "Software"), to deal in the Software without restriction, including
 * without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense,
 * and/or sell copies of the Software, and to permit persons to whom the Software is furnished
 * to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all copies or
 * substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS
 * FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR
 * COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER
 * IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN
 * CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
 *
 */

#ifndef _AUDIO_BOARD_DEFINITION_H_
#define _AUDIO_BOARD_DEFINITION_H_

#define BUTTON_VOLUP_ID           0     /* You need to define the GPIO pins of your board */
#define BUTTON_VOLDOWN_ID         1     /* You need to define the GPIO pins of your board */
#define BUTTON_MUTE_ID            2     /* You need to define the GPIO pins of your board */
#define BUTTON_SET_ID             3     /* You need to define the GPIO pins of your board */
#define BUTTON_MODE_ID            4     /* You need to define the GPIO pins of your board */
#define BUTTON_PLAY_ID            5     /* You need to define the GPIO pins of your board */
#define PA_ENABLE_GPIO            6     /* You need to define the GPIO pins of your board */
#define ADC_DETECT_GPIO           7     /* You need to define the GPIO pins of your board */
#define BATTERY_DETECT_GPIO       8     /* You need to define the GPIO pins of your board */
#define SDCARD_INTR_GPIO          9     /* You need to define the GPIO pins of your board */


/*
    I2S interface configuration
    You need to define the I2S pins of your board
    If you use I2S0, you can use the default pins.
*/

#define I2S0_BCK_IO 14  // BCK SCLK (2 SI4735 / AIR)
#define I2S0_WS_IO 15   // WS LRCKL DFS (3 SI4735 / AIR)
#define I2S0_DO_IO 21   // DO DOUT (1 SI4735 / AIR)
#define I2S0_DI_IO 4    // DI DIN
#define I2S0_MCK_IO 0   // -1 MCK (strap pin, keep high on boot)


#define RESET_PIN CONFIG_RESET_PIN
#define SAMPLE_RATE 48000 // 44100 //  


#define BOARD_PA_GAIN             (10) /* Power amplifier gain defined by board (dB) */

#define SDCARD_PWR_CTRL             -1
#define ESP_SD_PIN_CLK              -1
#define ESP_SD_PIN_CMD              -1
#define ESP_SD_PIN_D0               -1
#define ESP_SD_PIN_D1               -1
#define ESP_SD_PIN_D2               -1
#define ESP_SD_PIN_D3               -1
#define ESP_SD_PIN_D4               -1
#define ESP_SD_PIN_D5               -1
#define ESP_SD_PIN_D6               -1
#define ESP_SD_PIN_D7               -1
#define ESP_SD_PIN_CD               -1
#define ESP_SD_PIN_WP               -1



#endif
