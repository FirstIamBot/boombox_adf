
#include "board.h"
#include "bt_task.h"
#include "commons.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "esp_peripherals.h"
#include "esp_log.h"

#include "i2s_stream.h"
#include "audio_element.h"
#include "audio_pipeline.h"
#include "audio_event_iface.h"
#include "audio_idf_version.h"
#include "filter_resample.h"
#include "audio_mem.h"
#include "audio_common.h"

#include "esp_avrc_api.h"
#include "esp_bt.h"
#include "esp_bt_main.h"
#include "esp_bt_device.h"
#include "esp_gap_bt_api.h"
#include "esp_a2dp_api.h"
#include "a2dp_stream.h"
#include "board_pins_config.h"

#include "bluetooth_service.h"


#define BT_A2DP_STREAM
static const char *TAG = "BLUETOOTH_TASK";

extern audio_pipeline_handle_t pipeline;
extern audio_element_handle_t bt_stream_reader, i2s_stream_writer, selected_decoder;
extern audio_event_iface_msg_t msg;
extern audio_event_iface_handle_t evt;
extern esp_periph_set_handle_t set; 
extern audio_source_t g_current_source;
extern BoomBox_config_t xBoomBox_config; // Глобальная структура конфигурации Boombox  

esp_periph_handle_t bt_periph = NULL;
static bool g_a2dp_connect_state = false;

static void bt_app_avrc_ct_cb(esp_avrc_ct_cb_event_t event, esp_avrc_ct_cb_param_t *p_param)
{
    esp_avrc_ct_cb_param_t *rc = p_param;
    switch (event) {
        case ESP_AVRC_CT_METADATA_RSP_EVT: {
            uint8_t *tmp = audio_calloc(1, rc->meta_rsp.attr_length + 1);
            memcpy(tmp, rc->meta_rsp.attr_text, rc->meta_rsp.attr_length);
            ESP_LOGI(TAG, "AVRC metadata rsp: attribute id 0x%x, %s", rc->meta_rsp.attr_id, tmp);
            audio_free(tmp);
            break;
        }
        default:
            break;
    }
}

// Функция запуска BT проигрывателя 
void init_bt_player( ) {

    ESP_LOGI(TAG, "[ * ] Bluetooth player started");
    esp_log_level_set("*", ESP_LOG_INFO);
    esp_log_level_set(TAG, ESP_LOG_DEBUG);


    ESP_LOGI(TAG, "[ 2 ] Start codec chip");
    audio_board_handle_t board_handle = audio_board_init();
    audio_hal_ctrl_codec(board_handle->audio_hal, AUDIO_HAL_CODEC_MODE_DECODE, AUDIO_HAL_CTRL_START);
    ESP_LOGI(TAG, "[ 3 ] Create audio pipeline for playback");
    audio_pipeline_cfg_t pipeline_cfg = DEFAULT_AUDIO_PIPELINE_CONFIG();
    pipeline = audio_pipeline_init(&pipeline_cfg);
    ESP_LOGI(TAG, "[4] Create i2s stream to write data to codec chip");
    i2s_stream_cfg_t i2s_cfg = I2S_STREAM_CFG_DEFAULT();
    i2s_cfg.type = AUDIO_STREAM_WRITER;
    i2s_stream_writer = i2s_stream_init(&i2s_cfg);

    #ifdef BT_A2DP_STREAM
        ESP_LOGI(TAG, "[4.1] Get Bluetooth stream");
        a2dp_stream_config_t a2dp_config = {
            .type = AUDIO_STREAM_READER,
            .user_callback = {0},
        };
        bt_stream_reader = a2dp_stream_init(&a2dp_config);
        ESP_LOGI(TAG, "[4.2] Register all elements to audio pipeline");
        audio_pipeline_register(pipeline, bt_stream_reader, "bt");
        
        audio_pipeline_register(pipeline, i2s_stream_writer, "i2s");
        ESP_LOGI(TAG, "[4.3] Link it together [Bluetooth]-->bt_stream_reader-->i2s_stream_writer-->[codec_chip]");
        const char *link_tag[2] = {"bt", "i2s"};
        audio_pipeline_link(pipeline, &link_tag[0], 2);
        ESP_LOGI(TAG, "[ 5 ] Initialize peripherals");
        esp_periph_config_t periph_cfg = DEFAULT_ESP_PERIPH_SET_CONFIG();
        set = esp_periph_set_init(&periph_cfg);
        ESP_LOGI(TAG, "[5.2] Create Bluetooth peripheral");
        bt_periph = bt_create_periph();
    #else
        bluetooth_service_cfg_t bt_cfg = {
            .device_name = "ESP-ADF-SPEAKER",
            .mode = BLUETOOTH_A2DP_SINK,
            .user_callback.user_avrc_ct_cb = bt_app_avrc_ct_cb,
        };
        bluetooth_service_start(&bt_cfg);

        ESP_LOGI(TAG, "[3.2] Get Bluetooth stream");
        bt_stream_reader = bluetooth_service_create_stream();
        ESP_LOGI(TAG, "[3.2] Register all elements to audio pipeline");
        audio_pipeline_register(pipeline, bt_stream_reader, "bt");
        audio_pipeline_register(pipeline, i2s_stream_writer, "i2s");

        ESP_LOGI(TAG, "[3.3] Link it together [Bluetooth]-->bt_stream_reader-->i2s_stream_writer-->[codec_chip]");

        const char *link_tag[2] = {"bt", "i2s"};
        audio_pipeline_link(pipeline, &link_tag[0], 2);
        ESP_LOGI(TAG, "[ 4 ] Initialize peripherals");
        ESP_LOGI(TAG, "[4.1] Initialize Touch peripheral");
        ESP_LOGI(TAG, "[4.2] Create Bluetooth peripheral");
        esp_periph_handle_t bt_periph = bluetooth_service_create_periph();
    #endif
    ESP_LOGI(TAG, "[4.2] Start all peripherals");
    esp_periph_start(set, bt_periph);
    ESP_LOGI(TAG, "[ 5 ] Set up  event listener");
    audio_event_iface_cfg_t evt_cfg = AUDIO_EVENT_IFACE_DEFAULT_CFG();
    evt = audio_event_iface_init(&evt_cfg);

    ESP_LOGI(TAG, "[5.1] Listening event from all elements of pipeline");
    audio_pipeline_set_listener(pipeline, evt);
    ESP_LOGI(TAG, "[5.2] Listening event from peripherals");
    audio_event_iface_set_listener(esp_periph_set_get_event_iface(set), evt);
    ESP_LOGI(TAG, "[ 6 ] Start audio_pipeline");
    audio_pipeline_run(pipeline);
}
// Функция роботы BT проигрывателя
void bt_player_run( ) {
    #ifdef BT_A2DP_STREAM
    ESP_LOGI(TAG, "[ 8 ] Listen for all pipeline events");

    esp_err_t ret = audio_event_iface_listen(evt, &msg, portMAX_DELAY);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "[ * ] Event interface error : %d", ret);
        //continue;
    }

    if (msg.source_type == AUDIO_ELEMENT_TYPE_ELEMENT && msg.source == (void *) bt_stream_reader && msg.cmd == AEL_MSG_CMD_REPORT_MUSIC_INFO) {
        audio_element_info_t music_info = {0};
        audio_element_getinfo(bt_stream_reader, &music_info);

        ESP_LOGI(TAG, "[ * ] Receive music info from Bluetooth, sample_rates=%d, bits=%d, ch=%d",
                music_info.sample_rates, music_info.bits, music_info.channels);

        audio_element_set_music_info(i2s_stream_writer, music_info.sample_rates, music_info.channels, music_info.bits);
        i2s_stream_set_clk(i2s_stream_writer, music_info.sample_rates, music_info.bits, music_info.channels);
            //continue;
    }
    if (msg.source_type == AUDIO_ELEMENT_TYPE_ELEMENT && msg.source == (void *) bt_stream_reader && msg.cmd == AEL_MSG_CMD_REPORT_POSITION) {
        audio_element_info_t music_info = {0};
        audio_element_report_pos(bt_stream_reader);
        //continue;
    }
        /* Stop when the last pipeline element (i2s_stream_writer in this case) receives stop event */
    if (msg.source_type == AUDIO_ELEMENT_TYPE_ELEMENT && msg.source == (void *) i2s_stream_writer
            && msg.cmd == AEL_MSG_CMD_REPORT_STATUS && (((int)msg.data == AEL_STATUS_STATE_STOPPED) || ((int)msg.data == AEL_STATUS_STATE_FINISHED))) {
            ESP_LOGW(TAG, "[ * ] Stop event received");
            //  g_current_source = 2; // SOURCE_HTTP               
            //  deinit_bt_player();
    }

    #else
        // Here we can add other BT profiles support, like AVRCP commands handling
        // For example:
        /*
            periph_bluetooth_next(bt_periph);
            periph_bluetooth_prev(bt_periph);

            periph_bluetooth_stop(bt_periph);
            periph_bluetooth_pause(bt_periph);

            periph_bluetooth_play(bt_periph);

            periph_bluetooth_rewind(bt_periph);
            periph_bluetooth_fast_forward(bt_periph);        
        */
        audio_event_iface_msg_t msg;
        esp_err_t ret = audio_event_iface_listen(evt, &msg, portMAX_DELAY);
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "[ * ] Event interface error : %d", ret);
            //continue;
        }

        if (msg.source_type == AUDIO_ELEMENT_TYPE_ELEMENT && msg.source == (void *) bt_stream_reader
            && msg.cmd == AEL_MSG_CMD_REPORT_MUSIC_INFO) {
            audio_element_info_t music_info = {0};
            audio_element_getinfo(bt_stream_reader, &music_info);

            ESP_LOGI(TAG, "[ * ] Receive music info from Bluetooth, sample_rates=%d, bits=%d, ch=%d",
                     music_info.sample_rates, music_info.bits, music_info.channels);

            audio_element_set_music_info(i2s_stream_writer, music_info.sample_rates, music_info.channels, music_info.bits);
            i2s_stream_set_clk(i2s_stream_writer, music_info.sample_rates, music_info.bits, music_info.channels);
            //continue;
        }

        if ((msg.source_type == PERIPH_ID_TOUCH || msg.source_type == PERIPH_ID_BUTTON || msg.source_type == PERIPH_ID_ADC_BTN)) {
           // && (msg.cmd == PERIPH_TOUCH_TAP || msg.cmd == PERIPH_BUTTON_PRESSED || msg.cmd == PERIPH_ADC_BUTTON_PRESSED)

            if ((int) msg.data == get_input_play_id()) {
                ESP_LOGI(TAG, "[ * ] [Play] touch tap event");
                periph_bluetooth_play(bt_periph);
            } else if ((int) msg.data == get_input_set_id()) {
                ESP_LOGI(TAG, "[ * ] [Set] touch tap event");
                periph_bluetooth_pause(bt_periph);
            } else if ((int) msg.data == get_input_volup_id()) {
                ESP_LOGI(TAG, "[ * ] [Vol+] touch tap event");
                periph_bluetooth_next(bt_periph);
            } else if ((int) msg.data == get_input_voldown_id()) {
                ESP_LOGI(TAG, "[ * ] [Vol-] touch tap event");
                periph_bluetooth_prev(bt_periph);
            }
        }

        /* Stop when the Bluetooth is disconnected or suspended */
        if (msg.source_type == PERIPH_ID_BLUETOOTH && msg.source == (void *)bt_periph) {
            if (msg.cmd == PERIPH_BLUETOOTH_DISCONNECTED) {
                ESP_LOGW(TAG, "[ * ] Bluetooth disconnected");
                //break;
            }
        }
        /* Stop when the last pipeline element (i2s_stream_writer in this case) receives stop event */
        if (msg.source_type == AUDIO_ELEMENT_TYPE_ELEMENT && msg.source == (void *) i2s_stream_writer
            && msg.cmd == AEL_MSG_CMD_REPORT_STATUS && (((int)msg.data == AEL_STATUS_STATE_STOPPED) || ((int)msg.data == AEL_STATUS_STATE_FINISHED))) {
            ESP_LOGW(TAG, "[ * ] Stop event received");
            //break;
        }

    #endif
}
// Функция остановки BT проигрывателя 
void deinit_bt_player(){
    
    ESP_LOGI(TAG, "[ 9 ] DeInit Bluetooth");
    audio_pipeline_stop(pipeline);
    audio_pipeline_wait_for_stop(pipeline);
    audio_pipeline_terminate(pipeline);
    // Terminate the pipeline before removing the listener 
    audio_pipeline_remove_listener(pipeline);
    // Stop all periph before removing the listener
    esp_periph_set_stop_all(set);
    audio_event_iface_remove_listener(esp_periph_set_get_event_iface(set), evt);
    audio_event_iface_destroy(evt);
    // Release all resources 
    audio_pipeline_unregister(pipeline, bt_stream_reader);
    audio_pipeline_unregister(pipeline, i2s_stream_writer);
    audio_pipeline_deinit(pipeline);
    audio_element_deinit(bt_stream_reader);
    audio_element_deinit(i2s_stream_writer);
    esp_periph_set_destroy(set);
    #ifndef BT_A2DP_STREAM
        bluetooth_service_destroy();
    #endif
    ESP_LOGI(TAG, "Bluetooth completely disabled"); 
}


