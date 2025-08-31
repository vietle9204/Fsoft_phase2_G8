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
#include <stdlib.h>
#include <string.h>
#include "stdio.h"

  volatile int exit_code = 0;

/* User includes (#include below this line is not maintained by Processor Expert) */

#define measurement_Interval 1000
#define speed_Report_Interval 2500
#define brake_signal_timeout 2000
#define brake_actuator_timeout 5000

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

uint8_t temperature_state;
//int temperature = 0;

typedef enum {
    SENSOR_LIGHT_DARK,        // Tối
    SENSOR_LIGHT_DIM,         // �?nh sáng yếu
    SENSOR_LIGHT_BRIGHT,      // Sáng mạnh
    SENSOR_LIGHT_ERROR        // Lỗi cảm biến ánh sáng
} sensor_light;

uint8_t light_state;
//int light = 0;

typedef enum {
    SENSOR_DISTANCE_NEAR,     // Vật ở gần
    SENSOR_DISTANCE_MEDIUM,   // Vật ở khoảng cách trung bình
    SENSOR_DISTANCE_FAR,      // Vật ở xa
    SENSOR_DISTANCE_ERROR     // Lỗi cảm biến khoảng cách
} sensor_distance;

uint8_t distance_state;
//int distance = 0;

typedef enum {
    DOOR_CLOSED,        // Cửa đóng hoàn toàn
    DOOR_OPEN,          // Cửa mở hoàn toàn
    DOOR_OPENING,       // Cửa đang mở
    DOOR_LOCKED,        // Cửa khóa
    DOOR_ERROR          // Lỗi cảm biến hoặc cơ cấu
} sensor_OpenDoor;
uint8_t door_state;

typedef enum{
	Brake,                    //send to KIT3
	Get_left_motor_speed,     //send to KIT3
	Get_right_motor_speed,     //send to KIT3
	control_left_motor,       //  send to KIT2
	control_right_motor		  //  send to KIT2

}Can_Request;







/**/
int randomInt(int a, int b) {
    return a + rand() % (b - a + 1);
}


// init variable
	uint8_t l_BrakeState = BRAKE_WAIT_RESPONSE;
	int l_brake_flag = 0;
	uint8_t r_BrakeState = BRAKE_WAIT_RESPONSE;
	int r_brake_flag = 0;
	uint32_t Brake_start;

	float l_rps = 0;
	int   l_measurement_done =  0;

	float r_rps = 0;
	int   r_measurement_done =  0;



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
  	PINS_DRV_ClearPins(PTA, 1 << 14 | 1 << 16);
  }


  void FTM1_IC_Init(ftm_state_t *state)
  {
	  FTM_DRV_Init(INST_FLEXTIMER_IC1, &flexTimer_ic1_InitConfig, state);
	  FTM_DRV_InitInputCapture(INST_FLEXTIMER_IC1, &flexTimer_ic1_InputCaptureConfig);
	  FTM_DRV_StartNewSignalMeasurement(INST_FLEXTIMER_IC1, 0U);


  }

  void FTM2_IC_Init(ftm_state_t *state)
  {
	  FTM_DRV_Init(INST_FLEXTIMER_IC2, &flexTimer_ic2_InitConfig, state);
	  FTM_DRV_InitInputCapture(INST_FLEXTIMER_IC2, &flexTimer_ic2_InputCaptureConfig);
	  FTM_DRV_StartNewSignalMeasurement(INST_FLEXTIMER_IC2, 0U);

  }


  /* Callbacks declaration */
  extern void Measurement_IC1_Done(ic_event_t event, void *userData)
  {
  	(void) userData;
  	if(event ==  IC_EVENT_MEASUREMENT_COMPLETE)
  	{
  		l_measurement_done = 1;
  	}

  }

  int IC2_done = 0;
  /* Callbacks declaration */
  extern void Measurement_IC2_Done(ic_event_t event, void *userData)
  {
  	(void) userData;
  	if(event ==  IC_EVENT_MEASUREMENT_COMPLETE)
  	{
  		r_measurement_done = 1;
  	}

  }


  void PORTA_IRQHandler(void)
  {
      uint32_t flags = PINS_DRV_GetPortIntFlag(PORTA) & ((1 << 15U) | (1 << 17U));

      // PA15
      if (flags & (1 << 15)) {
          // Xử lý ngắt từ PA15
    	  if(l_BrakeState == BRAKE_WAIT_RESPONSE)
    		  l_BrakeState = BRAKE_RESPONSED;
          // clear interrupt flag
          PINS_DRV_ClearPinIntFlagCmd(PORTA, 15);
      }



      // PA17
      if (flags & (1 << 17)) {
          // Xử lý ngắt từ PA17
    	  if(r_BrakeState == BRAKE_WAIT_RESPONSE)
    	      r_BrakeState = BRAKE_RESPONSED;

      	// clear interrupt flag
          PINS_DRV_ClearPinIntFlagCmd(PORTA, 17);
      }


  }


  void PORTC_IRQHandler(void) {
	uint32_t flags = PINS_DRV_GetPortIntFlag(PORTC) & (0xFU << 12);

	// PC12
	if (flags & (1 << 12)) {
		// Xử lý ngắt từ PC12

		int temp = randomInt(0,3);

		temperature_state = (sensor_temperature)temp;

		PINS_DRV_ClearPinIntFlagCmd(PORTC, 12);
	}

	// PC13
	if (flags & (1 << 13)) {
		// Xử lý ngắt từ PC13

		 int light = randomInt(0,3);

		light_state = (sensor_light)light;


		PINS_DRV_ClearPinIntFlagCmd(PORTC, 13);
	}

	// PC14
	if (flags & (1 << 14)) {
		// Xử lý ngắt từ PC14

		int distance = randomInt(0,3);

		distance_state = (sensor_distance)distance;

		PINS_DRV_ClearPinIntFlagCmd(PORTC, 14);
	}

	// PC15
	if (flags & (1 << 15)) {
		// Xử lý ngắt từ PC15

		int door = randomInt(0,4);

		door_state = (sensor_OpenDoor)door;

		PINS_DRV_ClearPinIntFlagCmd(PORTC, 15);
	}

}


  /*
   * Initialize interrupt
   * install interrupt handler
   * manager priority
   */
	void InterruptInit(void) {
//		/*Can    */
//		INT_SYS_SetPriority(CAN0_ORed_IRQn, 0);
//		INT_SYS_EnableIRQ(CAN0_ORed_IRQn);
//
//		/*Lin	   */
//		INT_SYS_SetPriority(LPUART2_RxTx_IRQn, 1);
//		INT_SYS_EnableIRQ(LPUART2_RxTx_IRQn);

		/* enable interrupt port A and init handler */
		INT_SYS_InstallHandler(PORTA_IRQn, &PORTA_IRQHandler, NULL);
		INT_SYS_SetPriority(PORTA_IRQn, 2);
		INT_SYS_EnableIRQ(PORTA_IRQn);

		/* enable interrupt port C and init handler */
		INT_SYS_InstallHandler(PORTC_IRQn, &PORTC_IRQHandler, NULL);
		INT_SYS_SetPriority(PORTC_IRQn, 3);
		INT_SYS_EnableIRQ(PORTC_IRQn);

		/* FTM1_IC priority */
		INT_SYS_DisableIRQ(FTM1_Ch0_Ch1_IRQn);
		INT_SYS_SetPriority(FTM1_Ch0_Ch1_IRQn, 4);
		INT_SYS_EnableIRQ(FTM1_Ch0_Ch1_IRQn);

		/* FTM2_IC priority */
		INT_SYS_DisableIRQ(FTM2_Ch0_Ch1_IRQn);
		INT_SYS_SetPriority(FTM2_Ch0_Ch1_IRQn, 5);
		INT_SYS_EnableIRQ(FTM2_Ch0_Ch1_IRQn);

	}


	void Can_RequestHandler(uint8_t request, uint16_t data)
	{
		(void)data;
		switch(request)
		{
			case Brake:
				PINS_DRV_SetPins(PTD, 1 << 15 | 1 << 16);
				l_BrakeState = BRAKE_WAIT_RESPONSE;
				r_BrakeState = BRAKE_WAIT_RESPONSE;
				PINS_DRV_SetPins(PTA, 1 << 14);
				PINS_DRV_SetPins(PTA, 1 << 16);

				for(int i = 0; i < 480000; i++);
				PINS_DRV_ClearPins(PTA, 1 << 14);
				PINS_DRV_ClearPins(PTA, 1 << 16);
				l_brake_flag = 1;
				r_brake_flag = 1;
				Brake_start = OSIF_GetMilliseconds();

				break;






			default :
				break;
		}
	}






//	void Lin_RequestHandler(uint8_t request, uint16_t data)
//	{
//
//	}








	  /*
	   *
	   * Can
	   *
	   */

	  #define CAN_SLAVE_2

	  	#if defined(CAN_SLAVE_2)
	  	#define RX_MAILBOX_REQ    (0UL)
	  	#define RX_MSG_ID_REQ     (0x4UL)   // Nhận yêu cầu phanh

	  	#define TX_MAILBOX_SPEED  (1UL)
	  	#define TX_MSG_ID_SPEED   (0x5UL)   // Gửi tốc độ 2 bánh

	  	#define TX_MAILBOX_BRAKE  (2UL)
	  	#define TX_MSG_ID_BRAKE   (0x6UL)   // Phản hồi trạng thái phanh

	  	#endif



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
	  	int brake_flag = 0;
	  	void CAN_RxCallback(uint8_t instance,
	  	                    flexcan_event_type_t eventType,
	  	                    uint32_t mbIdx,
	  	                    void *userData)
	  	{
	  	    (void) instance;

	  	    if (eventType == FLEXCAN_EVENT_RX_COMPLETE)
	  	    {
	  	        flexcan_msgbuff_t *rxBuff = (flexcan_msgbuff_t *)userData;

	  		#if defined(CAN_SLAVE_2)
	  			if (rxBuff->msgId == RX_MSG_ID_REQ) {

	  				brake_flag = 1;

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
	  		       /* Configure RX message buffer with index RX_MSG_ID and RX_MAILBOX */
	  		       FLEXCAN_DRV_ConfigRxMb(INST_CANCOM1, RX_MAILBOX_REQ, &dataInfo, RX_MSG_ID_REQ);
	  		       FLEXCAN_DRV_Receive(INST_CANCOM1, RX_MAILBOX_REQ, &rxBuff);
	  		    /* Install callback and pass pointer to rxBuff */
	  		    FLEXCAN_DRV_InstallEventCallback(INST_CANCOM1, CAN_RxCallback, &rxBuff);
	  		}






	  		void HandleBrake(uint8_t wheel, uint8_t *brake_flag, uint8_t *state, float rps) {
	  			    if (*brake_flag == 1) {
	  			        if (*state == BRAKE_WAIT_RESPONSE) {
	  			            if ((OSIF_GetMilliseconds() - Brake_start) >= brake_signal_timeout) {
	  			                *state = BRAKE_FAULT_SIGNAL;
	  			                uint8_t brakeData[2] = {wheel, *state};
	  			                SendCANData(TX_MAILBOX_BRAKE, TX_MSG_ID_BRAKE, brakeData, 2);
	  			                *brake_flag = 0;
	  			                for(int i = 0; i < 480000; i++);
	  			            }
	  			        } else if (*state == BRAKE_RESPONSED) {
	  			            if (rps == 0.00f) {
	  			                *state = Brake_SUCCESSFUL;
	  			                uint8_t brakeData[2] = {wheel, *state};
	  			                SendCANData(TX_MAILBOX_BRAKE, TX_MSG_ID_BRAKE, brakeData, 2);
	  			              for(int i = 0; i < 480000; i++)
	  			            	  ;
	  			                *brake_flag = 0;
	  			            } else if ((OSIF_GetMilliseconds() - Brake_start) >= brake_actuator_timeout) {
	  			                *state = BRAKE_FAULT_ACTUATOR;
	  			                uint8_t brakeData[2] = {wheel, *state};
	  			                SendCANData(TX_MAILBOX_BRAKE, TX_MSG_ID_BRAKE, brakeData, 2);
	  			              for(int i = 0; i < 480000; i++)
	  			            	  ;
	  			                *brake_flag = 0;
	  			            }
	  			        }
	  			    }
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
	 * LIN
	 */
	#define USE_LIN_XCVR              (1U)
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

	#define LED_CMD1_ID   0x01
	#define LED_CMD2_ID   0x02
	#define LED_CMD3_ID   0x03
	#define STATUS_REQ_ID 0x04

	uint16_t timerOverflowInterruptCount = 0U;
	volatile uint16_t capturedValue = 0U;
	static volatile uint8_t g_lastId = 0U;

	uint8_t rxBuff[DATA_SIZE] = { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 };
	/*!
	 * @brief LPTMR Interrupt Service Routine
	 * The ISR will call LIN timeout service every 500us
	 */
	void LPTMR_ISR(void) {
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
	uint32_t lin1TimerGetTimeIntervalCallback0(uint32_t *ns) {
		static uint32_t previousCountValue = 0UL;
		uint32_t counterValue;
		counterValue = capturedValue;
		*ns = ((uint32_t) (counterValue
				+ timerOverflowInterruptCount * TIMER_COMPARE_VAL
				- previousCountValue)) * 1000UL / TIMER_TICKS_1US;
		timerOverflowInterruptCount = 0UL;
		previousCountValue = counterValue;

		return 0UL;
	}

	/**
	 * Func:     CallbackHandler()
	 * Desc:     Declare Callback handler function
	 */
	lin_callback_t LIN_Callback(uint32_t instance, lin_state_t *st) {
		(void) instance;
		lin_callback_t cb = st->Callback;

		switch (st->currentEventId) {
		case LIN_PID_OK:
			LIN_DRV_SetTimeoutCounter(INST_LIN1, TIMEOUT);
			  g_lastId = st->currentId;   // Cập nhật ID vừa nhận từ Master

			    if (g_lastId == STATUS_REQ_ID) {
			        uint8_t statusData[8] = {
			            temperature_state,
			            light_state,
			            distance_state,
			            door_state,
			            0, 0, 0, 0
			        };
			        LIN_DRV_SendFrameData(INST_LIN1, statusData, 8);
			    }
			    break;

		case LIN_RX_COMPLETED:


			(void) LIN_DRV_GotoIdleState(INST_LIN1);
			break;

		case LIN_TX_COMPLETED:
			(void) LIN_DRV_GotoIdleState(INST_LIN1);
			break;

		case LIN_CHECKSUM_ERROR:
		case LIN_READBACK_ERROR:
		case LIN_FRAME_ERROR:
		case LIN_RECV_BREAK_FIELD_OK:
			LIN_DRV_SetTimeoutCounter(INST_LIN1, TIMEOUT);
			break;

		default:
			break;
		}
		return cb;
	}

	void LIN_init() {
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

		/* Initialize LPTMR */
		LPTMR_DRV_Init(INST_LPTMR1, &lpTmr1_config0, false);
		INT_SYS_InstallHandler(LPTMR0_IRQn, LPTMR_ISR, (isr_t *) NULL);
		INT_SYS_EnableIRQ(LPTMR0_IRQn);
		LPTMR_DRV_StartCounter(INST_LPTMR1);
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

    ftm_state_t ftm1StateStruct;
    ftm_state_t ftm2StateStruct;

    uint32_t measurement_start = OSIF_GetMilliseconds();
	uint32_t reportSpeed_current = OSIF_GetMilliseconds();

  /*** Processor Expert internal initialization. DON'T REMOVE THIS CODE!!! ***/
  #ifdef PEX_RTOS_INIT
    PEX_RTOS_INIT();                   /* Initialization of the selected RTOS. Macro is defined by the RTOS component. */
  #endif
  /*** End of Processor Expert internal initialization.                    ***/

  /* Write your code here */
    OSIF_TimeDelay(1);

    BoardInit();

    FTM1_IC_Init(&ftm1StateStruct);

    FTM2_IC_Init(&ftm2StateStruct);

    InterruptInit();

    FlexCANInit();

    LIN_init();

//    LpuartInit();



  /* For example: for(;;) { } */



	while (1) {
		/* read the speed of left motor and right motor every 1 second */
		if (OSIF_GetMilliseconds() >= measurement_start + measurement_Interval) {
			// read the speed of left motor
			if (l_measurement_done) {
				uint16_t l_pulseCount = FTM_DRV_GetInputCaptureMeasurement(INST_FLEXTIMER_IC1, 0U);
				l_rps = 3125.0 / l_pulseCount; //  1/(l_pulseCount*20.0/62500.0);
			} else {
				l_rps = 0.00;
			}

			// read the speed of right motor
			if (r_measurement_done) {
				uint16_t r_pulseCount = FTM_DRV_GetInputCaptureMeasurement(INST_FLEXTIMER_IC2, 0U);
				r_rps = 3125.0 / r_pulseCount; //  1/(r_pulseCount*20.0/62500.0);
			} else {
				r_rps = 0.00;
			}

		   //reset , continuos measurement
		   l_measurement_done = 0;
		   r_measurement_done = 0;
		   FTM_DRV_StartNewSignalMeasurement(INST_FLEXTIMER_IC1, 0U);
		   FTM_DRV_StartNewSignalMeasurement(INST_FLEXTIMER_IC2, 0U);
		   measurement_start = OSIF_GetMilliseconds(); // reset start time


		}

		if(brake_flag)
		{
				Can_RequestHandler(Brake, 0);
				brake_flag = 0;
		}

		if (l_brake_flag == 1)
		{
//			PINS_DRV_TogglePins(PTD, 1 << 15);
			HandleBrake(0, (uint8_t*) &l_brake_flag, (uint8_t*) &l_BrakeState, l_rps);
		}
		if (r_brake_flag == 1)
		{
//			PINS_DRV_TogglePins(PTD, 1 << 16);
			HandleBrake(1, (uint8_t*) &r_brake_flag, (uint8_t*) &r_BrakeState, r_rps);
		}



		/* report by Can  */
		if (OSIF_GetMilliseconds() >= reportSpeed_current + speed_Report_Interval)
		{
			/* report speed both motor by Can*/
			uint8_t speed_left = (uint8_t)(int)(l_rps*50.0);
			uint8_t speed_right = (uint8_t)(int)(r_rps*50.0);

			uint8_t speedData[2] = {speed_left, speed_right};
			SendCANData(TX_MAILBOX_SPEED, TX_MSG_ID_SPEED, speedData, 2);

			reportSpeed_current = OSIF_GetMilliseconds();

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
