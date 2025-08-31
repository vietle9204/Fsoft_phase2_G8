/* ###################################################################
**     Filename    : main.c
**     Processor   : S32K1xx
**     Abstract    :
**         Main module.
**         This module contains user's application code.
**     Settings    :
**     Contents    :
**         No public methods
**
** ###################################################################*/
/*!
** @file main.c
** @version 01.00
** @brief
**         Main module.
**         This module contains user's application code.
*/
/*!
**  @addtogroup main_module main module documentation
**  @{
*/
/* MODULE main */


/* Including necessary module. Cpu.h contains other modules needed for compiling.*/
#include "Cpu.h"
#include "string.h"
#include "stdio.h"
#include "stdlib.h"
#include "clockMan1.h"
#include "canCom1.h"
#include "dmaController1.h"
//#include "csec1.h"
#include "pin_mux.h"
#include "flexcan_driver.h"


  volatile int exit_code = 0;

/* User includes (#include below this line is not maintained by Processor Expert) */

  typedef enum{
  	BRAKE_WAIT_RESPONSE = 0x00,
  	BRAKE_RESPONSED = 0x01,

	Brake_SUCCESSFUL = 0x02,

  	BRAKE_FAULT_COMM = 0x03,			 // CAN communication error
  	BRAKE_FAULT_SIGNAL = 0x04,			 // brake signal error: lost, signal interference
  	BRAKE_FAULT_ACTUATOR = 0x05,         // Braking successful but engine speed not reduced



  }Brake_State;

  typedef enum {
      SENSOR_TEMP_NORMAL,       // Nhiệt độ trong ngưỡng an toàn
      SENSOR_TEMP_HIGH,         // Nhiệt độ cao
      SENSOR_TEMP_LOW,          // Nhiệt độ thấp
      SENSOR_TEMP_ERROR         // Lỗi đ�?c cảm biến
  } sensor_temperature;

  int temperature_state;
  //int temperature = 0;

  typedef enum {
      SENSOR_LIGHT_DARK,        // Tối
      SENSOR_LIGHT_DIM,         // �?nh sáng yếu
      SENSOR_LIGHT_BRIGHT,      // Sáng mạnh
      SENSOR_LIGHT_ERROR        // Lỗi cảm biến ánh sáng
  } sensor_light;

  int light_state;
  //int light = 0;

  typedef enum {
      SENSOR_DISTANCE_NEAR,     // Vật ở gần
      SENSOR_DISTANCE_MEDIUM,   // Vật ở khoảng cách trung bình
      SENSOR_DISTANCE_FAR,      // Vật ở xa
      SENSOR_DISTANCE_ERROR     // Lỗi cảm biến khoảng cách
  } sensor_distance;

  int distance_state;
  //int distance = 0;

  typedef enum {
      DOOR_CLOSED,        // Cửa đóng hoàn toàn
      DOOR_OPEN,          // Cửa mở hoàn toàn
      DOOR_OPENING,       // Cửa đang mở
      DOOR_LOCKED,        // Cửa khóa
      DOOR_ERROR          // Lỗi cảm biến hoặc cơ cấu
  } sensor_OpenDoor;
  int door_state;

  typedef enum{
  	Brake,                    //send to KIT3
	Get_left_motor_speed,     //send to KIT3
	Get_right_motor_speed,     //send to KIT3
  	control_left_motor,       //  send to KIT2
  	control_right_motor		  //  send to KIT2

  }Can_Request;

  typedef enum{
	  GET_temperature_state,

   }LIN_Request;






	float l_rps = 0;
	float r_rps = 0;

	uint8_t l_brake_state = 0;
	uint8_t r_brake_state = 0;

	uint8_t temperature_sensor_state = 0;
	uint8_t light_sensor_state = 0;
	uint8_t distance_sensor_state = 0;
	uint8_t OpenDoor_sensor_state = 0;

	uint8_t wiper_state = 0;
	uint8_t headlight_state = 0;
	uint8_t air_conditioning_state = 0;

	// Flag báo dữ liệu thay đổi
	uint8_t flag_speed_changed = 1;
	uint8_t flag_brake_changed = 1;
	uint8_t flag_sensor_changed = 1;
	uint8_t flag_device_changed = 1;

	// Th�?i gian gửi định kỳ
	uint32_t lastSendTime = 0;


	/*
	 *
	 *
	 *
	 *
	 *
	 *
	 *
	 *
	 *
	 *
	 * Lin
	 *
	 *
	 *
	 *
	 *
	 *
	 */

	#define USE_LIN_XCVR              (1)
	#define LIN_XCVR_ENABLE_PIN       (9UL)
	#define LIN_XCVR_ENABLE_MASK      (0x1u << LIN_XCVR_ENABLE_PIN)
	#define LIN_XCVR_ENABLE_GPIO_PORT (PTE)
	  /* (CLK (MHz)* timer period (us) / Prescaler) */
	  #define TIMER_COMPARE_VAL             (uint16_t)(2000U)
	  #define TIMER_TICKS_1US               (uint16_t)(4U)
	  #define DATA_SIZE                     (8U)
	  #define FRAME_SLAVE_RECEIVE_DATA      (1U)
	  #define FRAME_MASTER_RECEIVE_DATA     (2U)
	  #define FRAME_GO_TO_SLEEP             (3U)
	  #define TIMEOUT                       (500U)

	  uint16_t timerOverflowInterruptCount = 0U;
	  volatile bool wakeupSignalFlag = false;

	#define LED_CMD1_ID   0x01
	#define LED_CMD2_ID   0x02
	#define LED_CMD3_ID   0x03
	#define STATUS_REQ_ID 0x04

	//volatile bool btn1_flag = false, btn2_flag = false, btn3_flag = false;
//	int lin_rx_done = 1;
	uint8_t lin_status[4];




	/*!
	 * @brief LPTMR Interrupt Service Routine
	 * The ISR will call LIN timeout service every 500us
	 */
	void LPTMR_ISR(void)
	{
	    /* Timer Interrupt Handler */
	    LIN_DRV_TimeoutService(INST_LIN1);
	    /* Increment overflow count */
	    timerOverflowInterruptCount++;
	    /* Clear compare flag */
	    LPTMR_DRV_ClearCompareFlag(INST_LPTMR1);
	}

	/*!
	 * @brief Callback function to get time interval in nano seconds
	 * @param[out] ns - number of nanoseconds passed since the last call of the function
	 * @return dummy value
	 */
	uint32_t lin1TimerGetTimeIntervalCallback0(uint32_t *ns)
	{
	    static uint32_t previousCountValue = 0UL;
	    uint32_t counterValue;

	    counterValue = LPTMR_DRV_GetCounterValueByCount(INST_LPTMR1);
	    *ns = ((uint32_t)(counterValue + timerOverflowInterruptCount * TIMER_COMPARE_VAL - previousCountValue)) * 1000U / TIMER_TICKS_1US;
	    timerOverflowInterruptCount = 0UL;
	    previousCountValue = counterValue;

	    return 0UL;
	}

	static volatile uint8_t g_lastId = 0U;
	/* Callback LIN Master */
	lin_callback_t LIN_Callback(uint32_t instance, lin_state_t * lin1_State)
	{
		(void)instance;

		    lin_callback_t callbackCurrent;
		    callbackCurrent = lin1_State->Callback;

			switch (lin1_State->currentEventId) {
			case LIN_PID_OK:
	            /* Set timeout */
	            LIN_DRV_SetTimeoutCounter(INST_LIN1, TIMEOUT);
	            g_lastId = lin1_State->currentId;
				if (lin1_State->currentId == STATUS_REQ_ID) {


					LIN_DRV_ReceiveFrameData(INST_LIN1, lin_status, 8); //


				}


				if (lin1_State->currentId == LED_CMD1_ID) {
					uint8_t tx_data[8] = {0 ,0, 0, 0, 0, 0, 0, 0};
					tx_data[0] = air_conditioning_state;
					LIN_DRV_SendFrameData(INST_LIN1, tx_data, 8);
				}
				if (lin1_State->currentId == LED_CMD2_ID) {
					uint8_t tx_data[8] = {0 ,0, 0, 0, 0, 0, 0, 0};
					tx_data[1] = headlight_state;
					LIN_DRV_SendFrameData(INST_LIN1, tx_data, 8);
				}
				if (lin1_State->currentId == LED_CMD3_ID) {
					uint8_t tx_data[8] = {0 ,0, 0, 0, 0, 0, 0, 0};
					tx_data[2] = wiper_state;
					LIN_DRV_SendFrameData(INST_LIN1, tx_data, 8);
				}

					break;
				case LIN_PID_ERROR:
					break;
				case LIN_TX_COMPLETED:

					LIN_DRV_GotoIdleState(INST_LIN1);
					break;

				case LIN_RX_COMPLETED:
					/* Go to idle mode */
					if (g_lastId == STATUS_REQ_ID) {
						for (int i = 0; i < 4; i++)
							lin_status[i] = lin1_State->rxBuff[i];

						flag_sensor_changed = 1;
					}
					LIN_DRV_GotoIdleState(INST_LIN1);
					break;
		        case LIN_CHECKSUM_ERROR:
		        case LIN_READBACK_ERROR:
		        case LIN_FRAME_ERROR:
		        case LIN_RECV_BREAK_FIELD_OK:
		            /* Set timeout */
		            LIN_DRV_SetTimeoutCounter(INST_LIN1, TIMEOUT);
		            break;
		        case LIN_WAKEUP_SIGNAL:
		            break;
		        case LIN_SYNC_ERROR:
		        case LIN_BAUDRATE_ADJUSTED:
		        case LIN_NO_EVENT:
		        case LIN_SYNC_OK:
		        default:
		            break;
		    }
		    return callbackCurrent;
		}


		void Lin_Init() {
		#if USE_LIN_XCVR
			/* Set LIN transceiver sleep pin direction */
			PINS_DRV_SetPinsDirection(LIN_XCVR_ENABLE_GPIO_PORT, LIN_XCVR_ENABLE_MASK);
			/* Wake up LIN transceiver */
			PINS_DRV_SetPins(LIN_XCVR_ENABLE_GPIO_PORT, LIN_XCVR_ENABLE_MASK);
		#endif
			/* Initialize LIN network interface */
			LIN_DRV_Init(INST_LIN1, &lin1_InitConfig0, &lin1_State);

			/* Install callback function */
			LIN_DRV_InstallCallback(INST_LIN1, (lin_callback_t) LIN_Callback);

			LIN_DRV_MasterSendHeader(INST_LIN1, STATUS_REQ_ID);

			/* Initialize LPTMR */
			LPTMR_DRV_Init(INST_LPTMR1, &lpTmr1_config0, false);
			INT_SYS_InstallHandler(LPTMR0_IRQn, LPTMR_ISR, (isr_t *) NULL);
			INT_SYS_EnableIRQ(LPTMR0_IRQn);
			LPTMR_DRV_StartCounter(INST_LPTMR1);

		}













/*
 *
 *
 *
 * CAN
 */





	#define CAN_MASTER

	/* CAN ID và Mailbox */
	#if defined(CAN_MASTER)
	#define TX_MAILBOX_REQ    (0UL)
	#define TX_MSG_ID_REQ     (0x4UL)   // Gửi yêu cầu phanh

	#define RX_MAILBOX_RESP   (1UL)
	#define RX_MSG_ID_RESP    (0x6UL)   // Nhận phản hồi trạng thái phanh

	#define RX_MAILBOX_SPEED   (2UL)
	#define RX_MSG_ID_SPEED    (0x5UL)   // Nhận tốc độ từ Slave

	#define TX_MAILBOX  (3UL)
	#define TX_MSG_ID   (7UL)
//	#define RX_MAILBOX  (8UL)
//	#define RX_MSG_ID   (9UL)
	#endif

	#if defined(SLAVE)
	#define RX_MAILBOX_REQ    (0UL)
	#define RX_MSG_ID_REQ     (0x4UL)   // Nhận yêu cầu phanh

	#define TX_MAILBOX_SPEED  (1UL)
	#define TX_MSG_ID_SPEED   (0x5UL)   // Gửi tốc độ 2 bánh

	#define TX_MAILBOX_BRAKE  (2UL)
	#define TX_MSG_ID_BRAKE   (0x6UL)   // Phản hồi trạng thái phanh

//	#define TX_MAILBOX  (8UL)
//	#define TX_MSG_ID   (9UL)
	#define RX_MAILBOX  (3UL)
	#define RX_MSG_ID   (7UL)
	#endif

//	/* Definition of the TX and RX message buffers depending on the bus role */
//	#if defined(MASTER)
//	#define TX_MAILBOX  (1UL)
//	#define TX_MSG_ID   (1UL)
//	#define RX_MAILBOX  (0UL)
//	#define RX_MSG_ID   (2UL)
//
//	#elif defined(SLAVE)
//	#define TX_MAILBOX  (0UL)
//	#define TX_MSG_ID   (2UL)
//	#define RX_MAILBOX  (1UL)
//	#define RX_MSG_ID   (1UL)
//	#endif




	/* Hàm gửi dữ liệu CAN */
	void SendCANData(uint32_t mailbox, uint32_t messageId, uint8_t * data, uint32_t len)
	{
	    flexcan_data_info_t dataInfo =
	    {
	        .data_length = len,
	        .msg_id_type = FLEXCAN_MSG_ID_STD,
	        .enable_brs  = false,
	        .fd_enable   = false,
	        .fd_padding  = 0U
	    };

	    FLEXCAN_DRV_ConfigTxMb(INST_CANCOM1, mailbox, &dataInfo, messageId);
	    FLEXCAN_DRV_Send(INST_CANCOM1, mailbox, &dataInfo, messageId, data);
	}



	/*
		 *
		 *  Callback CAN RX
		 */
	void CAN_RxCallback(uint8_t instance,
	                    flexcan_event_type_t eventType,
	                    uint32_t mbIdx,
	                    void *userData)
	{
	    (void) instance;

	    if (eventType == FLEXCAN_EVENT_RX_COMPLETE)
	    {
	        flexcan_msgbuff_t *rxBuff = (flexcan_msgbuff_t *)userData;

	#if defined(CAN_MASTER)
	        if (rxBuff->msgId == RX_MSG_ID_RESP)
	        {
	            if (rxBuff->data[0] == 0){
	            	l_brake_state = rxBuff->data[1];

	            } else {
	            	r_brake_state = rxBuff->data[1];

	            }
	            flag_brake_changed = 1;
	        }
	        else if (rxBuff->msgId == RX_MSG_ID_SPEED)
	        {
	            l_rps = rxBuff->data[0] / 50.0f;
	            r_rps = rxBuff->data[1] / 50.0f;
	            flag_speed_changed = 1;


	        }
	#endif
	        /* Re-arm only the mailbox that triggered */
	        FLEXCAN_DRV_Receive(INST_CANCOM1, mbIdx, rxBuff);
	    }
	}




	/*
	 *  Init CAN
	 *
	 */
		void FlexCANInit(void)
		{
		    FLEXCAN_DRV_Init(INST_CANCOM1, &canCom1_State, &canCom1_InitConfig0);

		    /* Cấu hình thông tin nhận */
		    flexcan_data_info_t dataInfo = {
		        .data_length = 2U,
		        .msg_id_type = FLEXCAN_MSG_ID_STD,
		        .enable_brs = false,
		        .fd_enable = false,
		        .fd_padding = 0U
		    };

		    static flexcan_msgbuff_t rxBuff;
		    /* Config RX MBs */
		    FLEXCAN_DRV_ConfigRxMb(INST_CANCOM1, RX_MAILBOX_RESP, &dataInfo, RX_MSG_ID_RESP);
		    FLEXCAN_DRV_ConfigRxMb(INST_CANCOM1, RX_MAILBOX_SPEED, &dataInfo, RX_MSG_ID_SPEED);

		    /* Start receive for both */
		    FLEXCAN_DRV_Receive(INST_CANCOM1, RX_MAILBOX_RESP, &rxBuff);
		    FLEXCAN_DRV_Receive(INST_CANCOM1, RX_MAILBOX_SPEED, &rxBuff);

		    /* Install callback and pass pointer to rxBuff */
		    FLEXCAN_DRV_InstallEventCallback(INST_CANCOM1, CAN_RxCallback, &rxBuff);
		}






/*
 *
 * UART
 *
 *
 *
 *
 */


	  /* Receive buffer size */
		#define RX_BUFFER_SIZE 128

	  /* Buffer used to receive data from the console */
		uint8_t rxByte;
		char rxBuffer[RX_BUFFER_SIZE];
		volatile uint8_t rxIndex = 0;

		char txBuffer[128];

  /* UART rx callback for continuous reception, byte by byte */
	int send_speed = 0;
    int speedL = 0, speedR = 0;
void RxCallback(void *driverState, uart_event_t event, void *userData) {
	 (void)driverState;
	    (void)userData;

	    if (event == UART_EVENT_RX_FULL)
	    {
	        if (rxIndex < sizeof(rxBuffer) - 1) {
	            rxBuffer[rxIndex++] = (char)rxByte;
	            rxBuffer[rxIndex] = '\0';
	        } else {
	            rxIndex = 0;
	        }

	        // Kiểm tra chuỗi nhận được
	        if (strstr(rxBuffer, "BRAKE LEFT") != NULL) {



	            rxIndex = 0; rxBuffer[0] = '\0';
	        }
	        else if (strstr(rxBuffer, "BRAKE RIGHT") != NULL) {



	            rxIndex = 0; rxBuffer[0] = '\0';
	        }
	        else if (strstr(rxBuffer, "STOP") != NULL) {

	        	 /* Gửi 1 frame yêu cầu phanh */
	        	 uint8_t reqData[1] = {0x01};
	        	 SendCANData(TX_MAILBOX_REQ, TX_MSG_ID_REQ, reqData, 1);

	        	 l_brake_state = 0;
	        	 r_brake_state = 0;


	            rxIndex = 0; rxBuffer[0] = '\0';
	        }

	        else if (strstr(rxBuffer, "SET SPEED:") != NULL) {
	            float speedLf = 0, speedRf = 0;
	            char *pos = rxBuffer + strlen("SET SPEED:");

	            sscanf(pos, "%f/%f", &speedLf, &speedRf);

	            // Ép kiểu float -> int
	            speedL = (int)speedLf;
	            speedR = (int)speedRf;

	            send_speed = 1;
//	            rxIndex = 0;

	        }

	        // nhận tiếp byte sau
	        LPUART_DRV_SetRxBuffer(INST_LPUART1, &rxByte, 1U);
	    }

}

  /*
   *
   */
  void LpuartInit(void)
  {

	  /* Initialize LPUART instance */
	   LPUART_DRV_Init(INST_LPUART1, &lpuart1_State, &lpuart1_InitConfig0);
	   /* Install the callback for rx events */
	   LPUART_DRV_InstallRxCallback(INST_LPUART1, RxCallback, NULL);
	   /*Start receive uart data */
	   LPUART_DRV_ReceiveData(INST_LPUART1, &rxByte, 1);
  }


	/**/
	void sendSpeed(void) {

	  sprintf(txBuffer, "SPEED:%.2f;%.2f\n", l_rps, r_rps);
	  LPUART_DRV_SendDataBlocking(INST_LPUART1, (const uint8_t *)txBuffer, strlen(txBuffer),100);
	}


	/**/
	void sendBrake(void) {


	    // Chuyển trạng thái sang chuỗi
	    const char* leftStatus;
	    const char* rightStatus;

	    switch (l_brake_state) {
	        case Brake_SUCCESSFUL:     leftStatus = "SUCCESSFUL"; break;
	        case BRAKE_FAULT_SIGNAL:     leftStatus = "SIGNAL_FAULT"; break;
	        case BRAKE_FAULT_ACTUATOR: leftStatus = "ACT_FAULT";  break;
	        default:                   leftStatus = "UNKNOWN";    break;
	    }

	    switch (r_brake_state) {
	        case Brake_SUCCESSFUL:     rightStatus = "SUCCESSFUL"; break;
	        case BRAKE_FAULT_SIGNAL:     rightStatus = "SIGNAL_FAULT"; break;
	        case BRAKE_FAULT_ACTUATOR: rightStatus = "ACT_FAULT";  break;
	        default:                   rightStatus = "UNKNOWN";    break;
	    }

	    // Tạo chuỗi dữ liệu
	    snprintf(txBuffer, sizeof(txBuffer), "BRAKE:%s;%s\n", leftStatus, rightStatus);

	    // Gửi qua LPUART
	    LPUART_DRV_SendDataBlocking(INST_LPUART1, (const uint8_t *)txBuffer, strlen(txBuffer), 1000);
	}


	/**/
	void sendSensors(void) {
	    const char *distanceStr;
	    const char *lightStr;
	    const char *humidityStr;
	    const char *doorStr;

	    // Xử lý Distance
	    switch (distance_state) {
	        case SENSOR_DISTANCE_NEAR:   distanceStr = "NEAR";   break;
	        case SENSOR_DISTANCE_MEDIUM: distanceStr = "MEDIUM"; break;
	        case SENSOR_DISTANCE_FAR:    distanceStr = "FAR";    break;
	        default:                     distanceStr = "ERROR";  break;
	    }

	    // Xử lý Light
	    switch (light_state) {
	        case SENSOR_LIGHT_DARK:   lightStr = "DARK";   break;
	        case SENSOR_LIGHT_DIM:    lightStr = "DIM";    break;
	        case SENSOR_LIGHT_BRIGHT: lightStr = "BRIGHT"; break;
	        default:                  lightStr = "ERROR";  break;
	    }

	    // Xử lý Humidity (dùng temperature_sensor_state)
	    switch (temperature_sensor_state) {
	        case 0:  humidityStr = "NORMAL"; break;
	        case 1:  humidityStr = "HIGH";   break;
	        default: humidityStr = "ERROR";  break;
	    }

	    // Xử lý Door
	    switch (door_state) {
	        case DOOR_CLOSED:  doorStr = "CLOSED";  break;
	        case DOOR_OPEN:    doorStr = "OPENED";  break;
	        case DOOR_OPENING: doorStr = "OPENING"; break;
	        case DOOR_LOCKED:  doorStr = "LOCKED";  break;
	        default:           doorStr = "ERROR";   break;
	    }

	    snprintf(txBuffer, sizeof(txBuffer),
	             "DISTANCE:%s;LIGHT:%s;HUMIDITY:%s;DOOR:%s\n",
	             distanceStr, lightStr, humidityStr, doorStr);
	    LPUART_DRV_SendDataBlocking(INST_LPUART1, (const uint8_t *)txBuffer, strlen(txBuffer), 100);
	}

	/**/
	void sendDevices(void) {

	    snprintf(txBuffer, sizeof(txBuffer),
	             "LIGHT:%s;AC:%s;WIPER:%s\n",
	             (headlight_state) ? "ON" : "OFF",
	             (air_conditioning_state) ? "ON" : "OFF",
	             (wiper_state) ? "ON" : "OFF");

	    LPUART_DRV_SendDataBlocking(INST_LPUART1, (const uint8_t *)txBuffer, strlen(txBuffer), 100);
	}




	/*
	 *
	 *
	 *
	 *
	 *
	 *
	 *
	 *
	 * port c
	 */


  void PORTC_IRQHandler(void) {
  	uint32_t flags = PINS_DRV_GetPortIntFlag(PORTC) ;

  	// set flag
  	flag_device_changed = 1;
  	// PC12
  	if (flags & (1 << 12)) {
  		// Xử lý ngắt từ PC12
  		air_conditioning_state ^= 1;

  		// send command by LIN


  		LIN_DRV_MasterSendHeader(INST_LIN1, LED_CMD1_ID);


  		PINS_DRV_ClearPinIntFlagCmd(PORTC, 12);
  	}

  	// PC13
  	if (flags & (1 << 13)) {
  		// Xử lý ngắt từ PC13
  		wiper_state ^= 1;

  		// send command by LIN
      	LIN_DRV_MasterSendHeader(INST_LIN1, LED_CMD2_ID);



  		PINS_DRV_ClearPinIntFlagCmd(PORTC, 13);
  	}

  	// PC15
  	if (flags & (1 << 15)) {
  		// Xử lý ngắt từ PC15
  		headlight_state ^= 1;

  		// send command by LIN
  		LIN_DRV_MasterSendHeader(INST_LIN1, LED_CMD3_ID);

  		PINS_DRV_ClearPinIntFlagCmd(PORTC, 15);
  	}



  }



    /*
     * Initialize interrupt
     * install interrupt handler
     * manager priority
     */
  	void InterruptInit(void) {
//  		/*Can    */
//  		INT_SYS_SetPriority(CAN0_ORed_IRQn, 0);
//  		INT_SYS_EnableIRQ(CAN0_ORed_IRQn);
//
//  		/*Lin	   */
//  		INT_SYS_SetPriority(LPUART2_RxTx_IRQn, 2);
//  		INT_SYS_EnableIRQ(LPUART2_RxTx_IRQn);

  		/* Uart */
  		INT_SYS_SetPriority(LPUART1_RxTx_IRQn, 1);
  		INT_SYS_EnableIRQ(LPUART1_RxTx_IRQn);

  		/* enable interrupt port C and init handler */
  		INT_SYS_InstallHandler(PORTC_IRQn, &PORTC_IRQHandler, NULL);
  		INT_SYS_SetPriority(PORTC_IRQn, 3);
  		INT_SYS_EnableIRQ(PORTC_IRQn);

  	}


	/*
	 * @brief : Initialize clocks, pins and power modes
	 */
	void BoardInit(void) {

		/* Initialize and configure clocks
		 *  -   Setup system clocks, dividers
		 *  -   Configure FlexCAN clock, GPIO
		 *  -   see clock manager component for more details
		 */
		CLOCK_SYS_Init(g_clockManConfigsArr, CLOCK_MANAGER_CONFIG_CNT,
				g_clockManCallbacksArr, CLOCK_MANAGER_CALLBACK_CNT);
		CLOCK_SYS_UpdateConfiguration(0U, CLOCK_MANAGER_POLICY_FORCIBLE);

		/* Initialize pins
		 *  -   Init FlexCAN and GPIO pins
		 *  -   See PinSettings component for more info
		 */
		PINS_DRV_Init(NUM_OF_CONFIGURED_PINS, g_pin_mux_InitConfigArr);
	}





/*!
  \brief The main function for the project.
  \details The startup initialization sequence is the following:
 * - startup asm routine
 * - main()
*/
int main(void)


{
  /* Write your local variable definition here */

  /*** Processor Expert internal initialization. DON'T REMOVE THIS CODE!!! ***/
  #ifdef PEX_RTOS_INIT
    PEX_RTOS_INIT();                   /* Initialization of the selected RTOS. Macro is defined by the RTOS component. */
  #endif
  /*** End of Processor Expert internal initialization.                    ***/

  /* Write your code here */

    BoardInit();
    LpuartInit();
    InterruptInit();
	FlexCANInit();

	Lin_Init();


	OSIF_TimeDelay(1);

  /* For example: for(;;) { } */
	while (1) {
		uint32_t now = OSIF_GetMilliseconds();
//
		// Kiểm tra th�?i gian định kỳ

		if (send_speed) {
			for (int i = 0; i < 48000; i++);
			uint8_t payload[2];
			payload[0] = 0;
			payload[1] = (uint8_t)(speedL + 128);
			SendCANData(TX_MAILBOX, TX_MSG_ID, payload, 2U);
			for (int i = 0; i < 9600000; i++)
				;
			payload[0] = 1;
			payload[1] = (uint8_t)(speedR + 128);
			SendCANData(TX_MAILBOX, TX_MSG_ID, payload, 2U);
				;

			send_speed = 0;
		}

			if (flag_speed_changed) {

//				sprintf(txBuffer, "SPEED:%.2f;%.2f\n", 2.51, 3.02);
				sendSpeed();
				flag_speed_changed = 0;

			}
//			for(int i = 0; i < 4800000; i++);
			if (flag_brake_changed) {
				sendBrake();
				flag_brake_changed = 0;

			}
//			for(int i = 0; i < 4800000; i++);
			if (flag_sensor_changed) {

				temperature_sensor_state = lin_status[0];
				light_sensor_state = lin_status[1];
				distance_sensor_state = lin_status[2];
				OpenDoor_sensor_state = lin_status[3];

				sendSensors();
				flag_sensor_changed = 0;

			}
//			for(int i = 0; i < 4800000; i++);
			if (flag_device_changed) {
				sendDevices();
				flag_device_changed = 0;

			}

//			for(int i = 0; i < 4800000; i++);
//			char* str = "DISTANCE:FAR;LIGHT:NORMAL;HUMIDITY:NORMAL;DOOR:OPENED\n";
//			LPUART_DRV_SendData(INST_LPUART1, (const uint8_t *)str, strlen(str));
//			for(int i = 0; i < 4800000; i++);
//	  		PINS_DRV_TogglePins(PTD, 1 << 15);
//			lastSendTime = now;
//		}

		if (now - lastSendTime >= 15000) {
			LIN_DRV_MasterSendHeader(INST_LIN1, STATUS_REQ_ID);
			lastSendTime = now;
		}
	}



  /*** Don't write any code pass this line, or it will be deleted during code generation. ***/
  /*** RTOS startup code. Macro PEX_RTOS_START is defined by the RTOS component. DON'T MODIFY THIS CODE!!! ***/
  #ifdef PEX_RTOS_START
    PEX_RTOS_START();                  /* Startup of the selected RTOS. Macro is defined by the RTOS component. */
  #endif
  /*** End of RTOS startup code.  ***/
  /*** Processor Expert end of main routine. DON'T MODIFY THIS CODE!!! ***/
  for(;;) {
    if(exit_code != 0) {
      break;
    }
  }
  return exit_code;
  /*** Processor Expert end of main routine. DON'T WRITE CODE BELOW!!! ***/
} /*** End of main routine. DO NOT MODIFY THIS TEXT!!! ***/

/* END main */
/*!
** @}
*/
/*
** ###################################################################
**
**     This file was created by Processor Expert 10.1 [05.21]
**     for the NXP S32K series of microcontrollers.
**
** ###################################################################
*/
