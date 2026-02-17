#include <stdio.h>
#include"freertos/FreeRTOS.h"
#include"freertos/task.h"
#include"driver/gpio.h"
#include"esp_log.h"
#include"esp_spi_flash.h"
#include"esp_heap_caps.h"
#include"esp_flash.h"
#include"esp_random.h"
#include"string.h"
// wifi header files
#include"esp_wifi.h"
#include"esp_netif.h"
#include"esp_event.h"
 #include "nvs_flash.h"
#define TASK1_TAG   "TASK1"
#define TASK2_TAG   "TASK2"
#define EEPROM_TAG "EEPROM_TASK"
#define FLASH_TAG   "Flash_Tag"
#define RAM_TAG "Ram_Tag"

#define I2C_READ_TAG "DUMMY_I2C_READ"
#define I2C_WRITE_TAG "DUMMT_I2C_WRITE"



#define TASK1_DELAY_MS (1000)
#define TASK2_DELAY_MS (2000)



// NOTE: Wifi icin tanimalamalar

#define NUM_SSIDS (2)
#define MAX_AP_COUNT 2
static const char* wifi_tag = "WIFI_SCANNER";
const char*  target_ssids[NUM_SSIDS] = {"SUPERONLINE_Wi-Fi_3GSZ","ESP32-AP-2"};



TaskHandle_t network_handle  = 0 , eeprom_handle= 0;
typedef void(*func_ptr)(int,int);


// NOTE: TASK NOTİFY




// NOTE: Create a semaphore to synchronize access to thre i2c


SemaphoreHandle_t i2c_semaphore;



// NOTE: Create a semaphore to synchronize access to the sensor data

SemaphoreHandle_t sensor_semaphore;

// NOTE :  create a sensor data variable

int sensor_data = 0;







void dummy_sensor_read()
{
    ESP_LOGI("SENSOR_READ_TAG","read sensor func started!");
    sensor_data++;
    vTaskDelay(1000 / portTICK_PERIOD_MS);
    ESP_LOGI("SENSOR_READ_TAG","read sensor func finished!");
}



void dummy_eeprom_write()
{
    ESP_LOGI("EEPROM_WRITE_TAG","write eeprom func started!");
    ESP_LOGI("EEPROM_WRITE_TAG","sensor data : %d",sensor_data);
    vTaskDelay(1000 / portTICK_PERIOD_MS);
    ESP_LOGI("EEPROM_WRITE_TAG","write eeprom func finished!");
}

// NOTE: Dummy I2C read functino

void dummy_i2c_read()
{
    ESP_LOGI(I2C_READ_TAG,"read i2c func started!");
    vTaskDelay(1000 / portTICK_PERIOD_MS);
    ESP_LOGI(I2C_READ_TAG,"read i2c func finished!");
}

// NOTE: Dummy I2C write func   

void dummy_i2c_write()
{
    ESP_LOGI(I2C_WRITE_TAG,"write i2c  func started!");
    vTaskDelay(1000 / portTICK_PERIOD_MS);
    ESP_LOGI(I2C_WRITE_TAG,"write i2c func finished!");
}






void eeprom_task(void* vpParameter)
{

 
    while(true)
    {
        /*
        // NOTE: Take semaphore xSemaphoreTake(hangi semaphore aliancak , ne kadar sure bekleyecek)
        if(xSemaphoreTake(i2c_semaphore,portMAX_DELAY) == pdTRUE)
        {
            ESP_LOGI("I2C_SEMAPHORE_TAG","I2C semaphore alindi!");
            dummy_i2c_read();
            dummy_i2c_write();
            xSemaphoreGive(i2c_semaphore);  // NOTE: Give semaphore xSemaphoreGive(hangi semaphore verilecek)
            ESP_LOGI("I2C_SEMAPHORE_TAG","I2C semaphore verildi!");
        }else{
            ESP_LOGW("I2C_SEMAPHORE_TAG","I2C semaphore alinamadi!");
        }
        */

        if(xSemaphoreTake(sensor_semaphore,portMAX_DELAY) == pdTRUE)
        {
            ESP_LOGI("SENSOR_SEMAPHORE_TAG","SENSOR semaphore alindi!");
            dummy_eeprom_write();
           
        }else{
            ESP_LOGW("SENSOR_SEMAPHORE_TAG","SENSOR semaphore alinamadi!");
        }
        



        vTaskDelay(pdMS_TO_TICKS(1000));
    }

}

static void process_scan_results(uint16_t ap_count,wifi_ap_record_t* ap_records)
{
    bool ssid_found = false;

    ESP_LOGI(wifi_tag,"processing scan results...");
    for(int i = 0; i < ap_count; i++)
    {
        ESP_LOGI(wifi_tag,
            "SSID:%s RSSI:%d CH:%d",
            (char*)ap_records[i].ssid,
            ap_records[i].rssi,
            ap_records[i].primary);
            
        for(int j = 0; j < NUM_SSIDS; j++)
        {
            if(strcmp((char*)ap_records[i].ssid, target_ssids[j]) == 0)
            {
                ssid_found = true;
                break;
            }
        }


    }

    uint32_t notification_value = ssid_found ? 1 : 0;
    if(network_handle != NULL)
    {
        if(eTaskGetState(network_handle) != eDeleted)
        {
            xTaskNotify(network_handle,notification_value,eSetValueWithOverwrite);
        }
    }
}

// void process_scan_results(uint16_t ap_count,wifi_ap_record_t* ap_records)
// {
//     ESP_LOGI(wifi_tag,"processing scan results...");
//     for(int i = 0; i < ap_count; i++)
//     {
//         ESP_LOGI(wifi_tag,"AP %d: %s",i,ap_records[i].ssid);
//     }
// }

static void wifi_event_handler(void* arg,esp_event_base_t event_base,int32_t event_id,void* event_data)
{
    if(event_base == WIFI_EVENT && event_id == WIFI_EVENT_SCAN_DONE)
    {
        uint16_t ap_count = MAX_AP_COUNT;
        wifi_ap_record_t ap_records[MAX_AP_COUNT];
        if(esp_wifi_scan_get_ap_records(&ap_count,ap_records) == ESP_OK)
        {
            process_scan_results(ap_count,ap_records);
        }else{
            ESP_LOGW(wifi_tag,"failed to get scan results!");
        }
    }
}   


void scan_wifi(wifi_scan_config_t* scan_config)
{
    ESP_LOGI(wifi_tag,"starting wifi scan...");
   if(esp_wifi_scan_start(scan_config,false) != ESP_OK) // NOTE: true ise blocking mode, false ise non-blocking mode
   {
    ESP_LOGE(wifi_tag,"wifi scan failed!");
   }
    ESP_LOGI(wifi_tag,"wifi scan finished!");
    vTaskDelay(pdMS_TO_TICKS(1000));
}

void network_task(void* vpParameter)
{
    wifi_scan_config_t scan_config = {0};
    uint32_t notification_value = 0;
    static int ssid_index = 0;
    while(true)
    {
        /*
        if(xSemaphoreTake(i2c_semaphore,portMAX_DELAY) == pdTRUE)
        {
            ESP_LOGI("task2_func","I2C semaphore alindi!");
            dummy_i2c_read();
            dummy_i2c_write();
            xSemaphoreGive(i2c_semaphore);  // NOTE: Give semaphore xSemaphoreGive(hangi semaphore verilecek)
            ESP_LOGI("task2_func","I2C semaphore verildi!");
        }else{
            ESP_LOGW("task2_func","I2C semaphore alinamadi!");
        }
        
       */ 
        
        // Read the sensor data
        // dummy_sensor_read();
        // // Give the sensor data to the eeprom task
        // xSemaphoreGive(sensor_semaphore);


        // vTaskDelay(pdMS_TO_TICKS(10000));
        
       

        // app_main içinde, WiFi init'ten ÖNCE:
        

   // NOTE: wifi 
   //  scan set scan config
        scan_config.ssid = (uint8_t*)target_ssids[ssid_index];
        scan_config.bssid = NULL;
        scan_config.scan_type = WIFI_SCAN_TYPE_ACTIVE;
        scan_config.channel = 0;
        scan_config.show_hidden = false;
        scan_config.scan_type = WIFI_SCAN_TYPE_PASSIVE,
        scan_config.scan_time.passive = 3000;

        scan_wifi(&scan_config);
        if(xTaskNotifyWait(0,0,&notification_value,portMAX_DELAY) == pdTRUE)
        {
            ESP_LOGI(wifi_tag,"Notification received! SSID found: %d",notification_value);
            if(notification_value == 1)
            {
                ESP_LOGI(wifi_tag,"SSID found! :%s Connecting to the network...",target_ssids[ssid_index]);
            }else{
                ESP_LOGI(wifi_tag,"SSID not found! :%s Connecting to the network...",target_ssids[ssid_index]);

            }
        }else{
            ESP_LOGW(wifi_tag,"Failed to wait for notification!");
        }
        ssid_index=(ssid_index + 1) % NUM_SSIDS;
        vTaskDelay(pdMS_TO_TICKS(10000));
    }

}



void app_main(void)
{

    esp_err_t ret = nvs_flash_init();
if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
    ESP_ERROR_CHECK(nvs_flash_erase());
    ret = nvs_flash_init();
}
ESP_ERROR_CHECK(ret);
    // NOTE: Create a semaphore to synchronize access to the i2c
    // ÖNEMLİ: Semaphore'u task'lardan ÖNCE oluşturmalıyız!
    i2c_semaphore = xSemaphoreCreateMutex();
    if(i2c_semaphore == NULL)
    {
        ESP_LOGI("I2C_SEMAPHORE_TAG","I2C semaphore olusturulamadi!");
        return;
    }
    ESP_LOGI("I2C_SEMAPHORE_TAG","I2C semaphore olusturuldu!");

    sensor_semaphore = xSemaphoreCreateBinary();
    if(sensor_semaphore == NULL)
    {
        ESP_LOGI("SENSOR_SEMAPHORE_TAG","SENSOR semaphore olusturulamadi!");
        return;
    }
    ESP_LOGI("SENSOR_SEMAPHORE_TAG","SENSOR semaphore olusturuldu!");
   

    // NOTE: Init WiFi Netif
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();
    // NOTE: Init WiFi
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    ESP_ERROR_CHECK(esp_wifi_start());
// esp_event_handler_instance_register(wifi eventi, tipi, handler, user_data, handle)
// WIFI_EVENT_SCAN_DONE : WIFI_EVENT_SCAN_DONE eventi için handler register eder.
// wifi_event_handler : WIFI_EVENT_SCAN_DONE eventi için handler fonksiyonu.
// NULL : user_data parametresi.
// NULL : handle parametresi.
    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT,WIFI_EVENT_SCAN_DONE,wifi_event_handler,NULL,NULL));

    BaseType_t result = xTaskCreate(network_task,"network_task",CONFIG_NETWORK_STACK_SIZE,NULL,CONFIG_NETWORK_TASK_PRIO,&network_handle);
    if(result != pdPASS )
    {
        ESP_LOGI(TASK2_TAG,"TASK2 olusturulamadi!");
    }else{
        ESP_LOGI(TASK2_TAG,"TASK2 olusturuldu!");
    }


    result = xTaskCreate(eeprom_task,"eeprom task",CONFIG_EEPROM_STACK_SIZE,NULL,CONFIG_EEPROM_TASK_PRIO,&eeprom_handle);
    if(result != pdPASS )
    {
        ESP_LOGI(EEPROM_TAG,"EEPROM TASK olusturulamadi!");
    }else{
        ESP_LOGI(EEPROM_TAG,"EEPROM TASK olusturuldu!");
    }





    // NOTE: Flash Size
    uint32_t flash_size = 0 ;
    esp_flash_get_size(NULL,&flash_size);
    ESP_LOGE(FLASH_TAG,"Size  %lu mb.",flash_size/(1024*1024));

    // Toplam ve kullanılabilir RAM

    size_t total_ram = 0;
    size_t free_ram  = 0;
    total_ram = heap_caps_get_total_size(MALLOC_CAP_8BIT);
    free_ram = heap_caps_get_free_size(MALLOC_CAP_8BIT);
    ESP_LOGW(RAM_TAG,"Ram size = %lu free size = %lu",total_ram/1024,free_ram/1024);

    srand((unsigned int)esp_random());


}
