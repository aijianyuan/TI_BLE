/******************************************************************************

@file  app_data.c

@brief This file contains the Data Stream application functionality.

Group: WCS, BTS
Target Device: cc23xx

******************************************************************************

 Copyright (c) 2022-2026, Texas Instruments Incorporated
 All rights reserved.

 Redistribution and use in source and binary forms, with or without
 modification, are permitted provided that the following conditions
 are met:

 *  Redistributions of source code must retain the above copyright
    notice, this list of conditions and the following disclaimer.

 *  Redistributions in binary form must reproduce the above copyright
    notice, this list of conditions and the following disclaimer in the
    documentation and/or other materials provided with the distribution.

 *  Neither the name of Texas Instruments Incorporated nor the names of
    its contributors may be used to endorse or promote products derived
    from this software without specific prior written permission.

 THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
 AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
 THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER OR
 CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS;
 OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
 OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE,
 EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

******************************************************************************


*****************************************************************************/

//*****************************************************************************
//! Includes
//*****************************************************************************
#include <string.h>
#include <time.h>
#include <ti/drivers/GPIO.h>
#include <ti/drivers/ADC.h>
#include <FreeRTOS.h>
#include <timers.h>
#include <ti/ble/profiles/data_stream/data_stream_profile.h>
#include "ti/ble/app_util/framework/bleapputil_api.h"
#include "ti/ble/app_util/menu/menu_module.h"
#include <app_main.h>
#include "ti_drivers_config.h"

//*****************************************************************************
//! Defines
//*****************************************************************************
#define DS_CCC_UPDATE_NOTIFICATION_ENABLED  1
#define ADC_SAMPLE_PERIOD_MS                100   // 采样周期，单位 ms（默认 10Hz）

//*****************************************************************************
//! Globals
//*****************************************************************************
static ADC_Handle    adcHandle      = NULL;
static TimerHandle_t adcTimerHandle = NULL;

//*****************************************************************************
//!LOCAL FUNCTIONS
//*****************************************************************************

static void DS_onCccUpdateCB( uint16 connHandle, uint16 pValue );
static void DS_incomingDataCB( uint16 connHandle, char *pValue, uint16 len );
static void ADC_sampleAndSend( char *pData );
static void ADC_timerCallback( TimerHandle_t xTimer );

//*****************************************************************************
//!APPLICATION CALLBACK
//*****************************************************************************
// Data Stream application callback function for incoming data
static DSP_cb_t ds_profileCB =
{
  DS_onCccUpdateCB,
  DS_incomingDataCB
};

//*****************************************************************************
//! Functions
//*****************************************************************************
/*********************************************************************
 * @fn      DS_onCccUpdateCB
 *
 * @brief   Callback from Data_Stream_Profile indicating ccc update
 *
 * @param   cccUpdate - pointer to data structure used to store ccc update
 *
 * @return  SUCCESS or stack call status
 */
static void DS_onCccUpdateCB( uint16 connHandle, uint16 pValue )
{
  if ( pValue == DS_CCC_UPDATE_NOTIFICATION_ENABLED)
  {
    MenuModule_printf(APP_MENU_PROFILE_STATUS_LINE, 0,
                      "DataStream status: CCC Update - connectionHandle: "
                      MENU_MODULE_COLOR_YELLOW "%d " MENU_MODULE_COLOR_RESET
                      "Notifications enabled", connHandle);

    // 手机开启 notification，启动 ADC 定时采样
    if ( adcTimerHandle != NULL )
    {
      xTimerStart( adcTimerHandle, 0 );
    }
  }
  else
  {
    MenuModule_printf(APP_MENU_PROFILE_STATUS_LINE, 0,
                      "DataStream status: CCC Update - connectionHandle: "
                      MENU_MODULE_COLOR_YELLOW "%d " MENU_MODULE_COLOR_RESET
                      "Notifications disabled", connHandle);

    // 手机关闭 notification，停止采样
    if ( adcTimerHandle != NULL )
    {
      xTimerStop( adcTimerHandle, 0 );
    }
  }
}

/*********************************************************************
 * @fn      ADC_timerCallback
 *
 * @brief   FreeRTOS 软件定时器回调，运行于 timer daemon task 上下文。
 *          通过 BLEAppUtil_invokeFunctionNoData 切换到 BLEAppUtil 任务
 *          上下文后再调用 DSP_sendData，确保 BLE 栈调用线程安全。
 */
static void ADC_timerCallback( TimerHandle_t xTimer )
{
  BLEAppUtil_invokeFunctionNoData( ADC_sampleAndSend );
}

/*********************************************************************
 * @fn      ADC_sampleAndSend
 *
 * @brief   在 BLEAppUtil 任务上下文中采集 ADC 并通过 BLE notification 发送。
 *          数据格式：[高字节, 低字节]，原始 12-bit ADC 值。
 */
static void ADC_sampleAndSend( char *pData )
{
  uint16_t adcValue;
  uint8_t  adcBuf[2];

  if ( adcHandle == NULL )
  {
    return;
  }

  if ( ADC_convert( adcHandle, &adcValue ) == ADC_STATUS_SUCCESS )
  {
    adcBuf[0] = (uint8_t)( adcValue >> 8 );    // 高字节
    adcBuf[1] = (uint8_t)( adcValue & 0xFF );  // 低字节
    DSP_sendData( adcBuf, sizeof( adcBuf ) );
  }
}

/*********************************************************************
 * @fn      DS_incomingDataCB
 *
 * @brief   Callback from Data_Stream_Profile indicating incoming data
 *
 * @param   dataIn - pointer to data structure used to store incoming data
 *
 * @return  SUCCESS or stack call status
 */
static void DS_incomingDataCB( uint16 connHandle, char *pValue, uint16 len )
{
  bStatus_t status = SUCCESS;
  char dataOut[] = "Data size is too long";
  uint16 i = 0;

  // Clear lines
  MenuModule_clearLines(APP_MENU_PROFILE_STATUS_LINE1, APP_MENU_PROFILE_STATUS_LINE3);

  // Toggle LEDs to indicate that data was received
  GPIO_toggle( CONFIG_GPIO_LED_RED );
  GPIO_toggle( CONFIG_GPIO_LED_GREEN );

  // The incoming data length was too large
  if ( len == 0 )
  {
    MenuModule_printf(APP_MENU_PROFILE_STATUS_LINE1, 0,
                      "DataStream status: Incoming data - connectionHandle: "
                      MENU_MODULE_COLOR_YELLOW "%d " MENU_MODULE_COLOR_RESET
                      "Error: " MENU_MODULE_COLOR_RED "%s" MENU_MODULE_COLOR_RESET,
                      connHandle, dataOut);

    // Send error message over GATT notification
    status = DSP_sendData( (uint8 *)dataOut, sizeof( dataOut ) );
  }

  // New data received from peer device
  else
  {
    // Print the incoming data information
    MenuModule_printf(APP_MENU_PROFILE_STATUS_LINE1, 0,
                      "DataStream status: Incoming data - "
                      "connectionHandle: " MENU_MODULE_COLOR_YELLOW "%d " MENU_MODULE_COLOR_RESET
                      "length: " MENU_MODULE_COLOR_YELLOW "%d " MENU_MODULE_COLOR_RESET,
                      connHandle, len);

    // Change upper case to lower case and lower case to upper case
    for ( i = 0; i < len; i++ )
    {
      if ( pValue[i] >= 'a' && pValue[i] <= 'z' )
      {
        pValue[i] = pValue[i] - 32;
      }
      else if ( pValue[i] >= 'A' && pValue[i] <= 'Z' )
      {
        pValue[i] = pValue[i] + 32;
      }
    }

    // Echo the incoming data over GATT notification
    status = DSP_sendData( (uint8 *)pValue, len );

    // Print a message that the notification was sent successfully
    MenuModule_printf(APP_MENU_PROFILE_STATUS_LINE3, 0,
                        "Echo status: " MENU_MODULE_COLOR_YELLOW "%d" MENU_MODULE_COLOR_RESET,
                        status);
  }
}

/*********************************************************************
 * @fn      DataStream_start
 *
 * @brief   This function is called after stack initialization,
 *          the purpose of this function is to initialize and
 *          register the Data Stream profile.
 *
 * @return  SUCCESS or stack call status
 */
bStatus_t DataStream_start( void )
{
  bStatus_t status = SUCCESS;

  // 先注册 GATT 服务，确保 BLE 服务始终可见
  status = DSP_start( &ds_profileCB );
  if( status != SUCCESS )
  {
    return status;
  }

  // 初始化 ADC 驱动（Board_init 未调用 ADC_init，需手动调用）
  ADC_init();

  // 打开 ADC（CONFIG_ADC_0 在 syscfg 中配置，对应 DIO23）
  ADC_Params adcParams;
  ADC_Params_init( &adcParams );
  adcHandle = ADC_open( CONFIG_ADC_0, &adcParams );
  if ( adcHandle == NULL )
  {
    // ADC 初始化失败：BLE 服务仍正常，但无法发送 ADC 数据
    MenuModule_printf(APP_MENU_PROFILE_STATUS_LINE, 0,
                      "DataStream: ADC open failed - check SysConfig rebuild");
    // 不 return FAILURE，让 BLE 服务继续工作
  }
  else
  {
    // 创建自动重载的 FreeRTOS 软件定时器，周期 ADC_SAMPLE_PERIOD_MS ms
    adcTimerHandle = xTimerCreate( "ADC",
                                   pdMS_TO_TICKS( ADC_SAMPLE_PERIOD_MS ),
                                   pdTRUE,        // 自动重载
                                   NULL,
                                   ADC_timerCallback );
  }

  // Set LEDs
  GPIO_write( CONFIG_GPIO_LED_RED, CONFIG_LED_OFF );
  GPIO_write( CONFIG_GPIO_LED_GREEN, CONFIG_LED_ON );

  return ( SUCCESS );
}
