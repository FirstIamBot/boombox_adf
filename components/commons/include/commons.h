#ifndef _INCLUDE_COMMON_H
#define _INCLUDE_COMMON_H

#include <stdint.h>
#include <string.h>
#include <stdbool.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"

/***********************************************
 * 
 * For air_speaker
 * 
 * ******************************************* */
#define BANDIDx     1
#define MODIDx      2
#define STEPFM      3
#define STEPAM      4
#define BANDFM      5
#define BANDAM      6
#define BANDSSB     7
#define STEPUP      8
#define STEPDOWN    9
#define UP_SEEK     10
#define STEP_STATION_UP     11
#define STEP_STATION_DOWN   12
#define AGCGAIN     13
#define SLIDER_AGC  14
#define SLIDER_VOL  15
#define SET_FREQ    16
/***********************************************
 * 
 * 
 * ******************************************* */
#define LW_BAND_TYPE 0
#define MW_BAND_TYPE 1
#define SW_BAND_TYPE 2
#define FM_BAND_TYPE 3

#define AM          0
#define LSB         1
#define USB         2
#define CW          3
#define FM          4

#define AIR_SPEAKER 1
#define BT_SPEAKER 2
#define WEB_SPEAKER 3

#define MAX_FOUND_STATIONS 49
//=================  Структура данных режимов роботы  Boombox =====
typedef enum
{
  eAir,
  eBT,
  eWeb,
} ModeBoombox_t;
//=================  Структура данных режимов роботы  Плеера =====
typedef enum
{
  eSTOP = 0,
  ePLAY = 1,
  ePAUSE = 2,
  eFOWARD = 3,
  eNEXT = 4,
} ModePLAYER_t;
//=================  Структура данных обработки нажатия кнопок Web Server ======================

//=================  Структура данных обработки нажатия кнопок lvgl ===========================
typedef enum
{   // Элементы управления радиоприемником
    ebandIDx = BANDIDx,       // Выбор диапазона. ucValue = LW-0, MW-1, Sw-2, FM-3 
    eModIdx = MODIDx,        // Выбор модуляции. ucValue = AM-0, FM-1, LSB-2, USB-3, SSB-4
    eStepFM = STEPFM,        // Шаг перестройки FM
    eStepAM = STEPAM,        // Шаг перестройки AM
    eBandWFM = BANDFM,       // Полоса пропускания FM. 
                                        //  ucValue = 
                                        //  0  Automatically select proper channel filter (Default) |
                                        //  1  Force wide (110 kHz) channel filter |
                                        //  2  Force narrow (84 kHz) channel filter |
                                        //  3  Force narrower (60 kHz) channel filter |
                                        //  4  Force narrowest (40 kHz) channel filter |
    eBandWAM = BANDAM,       // Полоса пропускания AM.
                                        //  ucValue = 
                                        //  0 = 6 kHz Bandwidth
                                        //  1 = 4 kHz Bandwidth
                                        //  2 = 3 kHz Bandwidth
                                        //  3 = 2 kHz Bandwidth
                                        //  4 = 1 kHz Bandwidth
                                        // 5 = 1.8 kHz Bandwidth
                                        // 6 = 2.5 kHz Bandwidth, gradual roll off
    eBandWSSB = BANDSSB,     // Полоса пропускания SSB
    eStepUP = STEPUP,        // Переход на одну станцию в верх
    eStepDown = STEPDOWN,    // Переход на одну станцию в верх
    eSeekUP = UP_SEEK,       // Поиск станций вверх
    eStationStepUP = STEP_STATION_UP,    // Перестройка вверх с шагом
    eStationStepDOWN = STEP_STATION_DOWN,  // Перестройка вниз с шагом
    eAGCgain    = AGCGAIN,    // Включение/выключение AGC
    eSlider_agc = SLIDER_AGC, // Регулировка AGC
    eslider_vol = SLIDER_VOL, // Громкость 
    eSetFreq = SET_FREQ,       // Установка частоты
    // Элементы управления BT и HTTP плеером
    ePlayCNTR = 17, // 0 - STOP
                    // 1 - PLAY
                    // 2 - PAUSE
                    // 3 - FOWARD
                    // 4 - NEXT
} DataDescription_t;

//================  Структура данных помещаемых в очередь  для обработки в МК  =================
typedef struct
{
    bool State;                         // Статус Структуры, false-изменений не было, true-изменений было
    ModeBoombox_t eModeBoombox;         // режим работы Boombox 
    DataDescription_t eDataDescription; // название Элемента
    int ucValue;                        // Значение Элемента
} Data_GUI_Boombox_t;

typedef enum
{
    eEmpty = 0,
    eFreq = 1,          // Значение частоты
} AirWebDescription_t;
//================  Структура данных помещаемых в очередь  для вывода на GUI  =================

typedef struct
{
    uint8_t ucBand;         //  значение  диапазона AM/SW/SSB/FM   
    uint8_t ucStationIDx;   // значение номера станции из списка
    uint16_t ucFreq;        //  значение  частоты
    uint8_t ucSNR;          //  значение  SNR
    uint8_t ucRSSI;         //  значение  RSSI
    uint8_t ucslider_vol;   // значение громкости
    char *vcBand;           // Текстовое значение  диапазона AM/SW/SSB/FM  
    char *vcFreqRange;      // Текстовое значение kHz/MHz 
    char *vcStereoMono;// Текстовое значение стерео/моно
    char *vcBW;        // Текстовое значение полосы пропускания 
    char *vcStep;      // Текстовое значение шага перестройки
    char *vcRDSdata;   // Текстовая информация от RDS
}AirDescription_t;

typedef struct
{
    const char *vcURIStation;  // Текстовое значение URI станции 
    const char *vcStation;     // Текстовое значение станции
    uint8_t ucStationIDx;  // значение номера станции из списка
    char vcIP[64];      // Текущий IP адрес Wi-Fi + RSSI (статический буфер)
    const char *vcTitle;      // Текстовое значение Заглавия (для Web Radio)
    const char *vcArtist;     // Текстовое значение Артиста (для Web Radio)
    const char *vcAlbum;      // Текстовое значение Альбома (для Web Radio)

}WebDescription_t;

typedef struct
{
    char *vcTitle;      // Текстовое значение Заглавия 
    char *vcArtist;     // Текстовое значение Артиста
    char *vcAlbum;      // Текстовое значение Альбома

}BtDescription_t;

typedef struct
{
    bool State;         //  Статус Структуры, false-изменений не было, true-изменений не было
    ModeBoombox_t eModeBoombox;
    AirDescription_t eAirDescription;
    WebDescription_t eWebDescription;
    BtDescription_t eBtDescription;
    //AirWebDescription_t eDataDescription;  // название Элемента
} Data_Boombox_GUI_t;

//================  Структура данных конфигурации эфирного приёмника  =================
typedef struct {
    uint8_t currentStationIndex; // Индекс текущей станции в массиве stations
    uint16_t stations[50];
} si4735_station_t;

// Структура данных для сохранения временных(текущих) данных AIR PLAYER в Flash
typedef struct {
    uint8_t currentBandType;    // Тип текущего диапазона (FM, LW, MW, SW)  
    uint8_t currentMod;         // Текущий режим (AM, SSB, FM)  
    uint16_t currentStepFM;     // Шаг настройки FM  
    uint16_t currentStepAM;     // Шаг настройки AM   
    uint16_t currentFrequency;  // Текущая частота
    uint8_t currentVOL;         // Текущий уровень громкости  
    uint8_t BandWidthFM;        // Ширина полосы FM   
    uint8_t BandWidthAM;        // Ширина полосы AM    
    uint8_t BandWidthSSB;       // Ширина полосы SSB     
    uint8_t currentAGCgain;     // Текущее значение AGC     
    uint8_t onoffAGCgain;       // Включение/выключение AGC (0 = включено, 1 = выключено)
    uint8_t rssi_thresh_seek;   // Минимальный уровень RSSI для принятия станции
    uint8_t snr_thresh_seek;    //Минимальный уровень SNR для принятия станции
    //si4735_station_t air_station; // Структура для хранения информации о станции
    si4735_station_t air_FM_station; // Структура для хранения информации о станции
    si4735_station_t air_LW_station; // Структура для хранения информации о станции
    si4735_station_t air_MW_station; // Структура для хранения информации о станции
    si4735_station_t air_SW_station; // Структура для хранения информации о станции
} air_config_t;

typedef struct commons
{
    /* data */
}web_config_t;


typedef struct
{
    ModeBoombox_t eModeBoombox; // режим работы Boombox 
    uint8_t current_source;     // текущий источник (AIR_SPEAKER, BT_SPEAKER, WEB_SPEKER)
    air_config_t air_radio_config; // конфигурация эфирного приёмника
    uint16_t Volume;
    // Добавить конфигурации BT и WEB
    //bt_config_t bt_config;
    //web_config_t web_config;
} BoomBox_config_t;

void gui_boombox_queue_init(void);
void boombox_gui_queue_init(void);

extern QueueHandle_t xGuiToBoomboxQueue;
extern QueueHandle_t xBoomboxToGuiQueue;

#endif 

/* COMMON_H_ */