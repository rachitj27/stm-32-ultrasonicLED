/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Ultrasonic sensor LED control - INTERRUPT VERSION
  * @details        : Uses EXTI interrupts for echo pin detection
  *
  * Connections:
  * PA0 - HC-SR04 Trigger
  * PA1 - HC-SR04 Echo (interrupt-driven)
  * PA5 - LED (+ 220Ω resistor to LED anode, cathode to GND)
  ******************************************************************************
  */

#include <stdint.h>

/* ============ STM32F446 Register Definitions ============ */

/* RCC Registers */
#define RCC_BASE            0x40023800UL
#define RCC_CR              (*(volatile uint32_t *)(RCC_BASE + 0x00))
#define RCC_PLLCFGR         (*(volatile uint32_t *)(RCC_BASE + 0x04))
#define RCC_CFGR            (*(volatile uint32_t *)(RCC_BASE + 0x08))
#define RCC_AHB1ENR         (*(volatile uint32_t *)(RCC_BASE + 0x30))
#define RCC_APB1ENR         (*(volatile uint32_t *)(RCC_BASE + 0x40))
#define RCC_APB2ENR         (*(volatile uint32_t *)(RCC_BASE + 0x44))

/* FLASH Registers */
#define FLASH_BASE          0x40023C00UL
#define FLASH_ACR           (*(volatile uint32_t *)(FLASH_BASE + 0x00))

/* GPIOA Registers */
#define GPIOA_BASE          0x40020000UL
#define GPIOA_MODER         (*(volatile uint32_t *)(GPIOA_BASE + 0x00))
#define GPIOA_OTYPER        (*(volatile uint32_t *)(GPIOA_BASE + 0x04))
#define GPIOA_OSPEEDR       (*(volatile uint32_t *)(GPIOA_BASE + 0x08))
#define GPIOA_PUPDR         (*(volatile uint32_t *)(GPIOA_BASE + 0x0C))
#define GPIOA_IDR           (*(volatile uint32_t *)(GPIOA_BASE + 0x10))
#define GPIOA_ODR           (*(volatile uint32_t *)(GPIOA_BASE + 0x14))
#define GPIOA_BSRR          (*(volatile uint32_t *)(GPIOA_BASE + 0x18))

/* TIM2 Registers */
#define TIM2_BASE           0x40000000UL
#define TIM2_CR1            (*(volatile uint32_t *)(TIM2_BASE + 0x00))
#define TIM2_PSC            (*(volatile uint32_t *)(TIM2_BASE + 0x28))
#define TIM2_ARR            (*(volatile uint32_t *)(TIM2_BASE + 0x2C))
#define TIM2_CNT            (*(volatile uint32_t *)(TIM2_BASE + 0x24))

/* SysTick Registers */
#define SYST_CSR            (*(volatile uint32_t *)(0xE000E010UL))
#define SYST_RVR            (*(volatile uint32_t *)(0xE000E014UL))
#define SYST_CVR            (*(volatile uint32_t *)(0xE000E018UL))

/* SYSCFG Registers (for EXTI configuration) */
#define SYSCFG_BASE         0x40013800UL
#define SYSCFG_EXTICR1      (*(volatile uint32_t *)(SYSCFG_BASE + 0x08))

/* EXTI Registers (External Interrupt) */
#define EXTI_BASE           0x40013C00UL
#define EXTI_IMR            (*(volatile uint32_t *)(EXTI_BASE + 0x00))
#define EXTI_RTSR           (*(volatile uint32_t *)(EXTI_BASE + 0x08))
#define EXTI_FTSR           (*(volatile uint32_t *)(EXTI_BASE + 0x0C))
#define EXTI_PR             (*(volatile uint32_t *)(EXTI_BASE + 0x14))

/* NVIC Registers (Nested Vectored Interrupt Controller) */
#define NVIC_ISER0          (*(volatile uint32_t *)(0xE000E100UL))
#define NVIC_ISER1          (*(volatile uint32_t *)(0xE000E104UL))

/* ============ Global Variables ============ */
volatile uint32_t milliseconds = 0;
volatile uint32_t start_time = 0;
volatile uint32_t end_time = 0;
volatile uint16_t distance = 0;
volatile uint8_t echo_state = 0;  // 0 = idle, 1 = waiting for rising, 2 = measuring
volatile uint8_t measurement_complete = 0;

/* ============ Function Prototypes ============ */
void SystemClock_Config(void);
void GPIO_Init(void);
void TIM2_Init(void);
void SysTick_Init(void);
void EXTI_Init(void);
void delay_ms(uint32_t ms);
void delay_us(uint32_t us);
void trigger_sensor(void);

/* ============ Main Function ============ */
int main(void) {
    /* Initialize system */
    SystemClock_Config();
    GPIO_Init();
    TIM2_Init();
    SysTick_Init();
    EXTI_Init();  // Configure PA1 interrupt

    /* Main loop */
    while(1) {
        /* Trigger the sensor */
        trigger_sensor();

        /* Wait for measurement to complete (with timeout) */
        uint32_t timeout = milliseconds;
        measurement_complete = 0;

        while(!measurement_complete) {
            if((milliseconds - timeout) > 50) {
                // Timeout - no valid reading
                distance = 0;
                echo_state = 0;
                break;
            }
        }

        /* Control LED based on distance */
        if(distance > 0 && distance < 200) {
            GPIOA_BSRR = (1 << 5);      // Turn LED ON
            delay_ms(1000);             // Keep on for 1 second
        } else {
            GPIOA_BSRR = (1 << 21);     // Turn LED OFF
        }

        delay_ms(100);  // Wait before next reading
    }
}

/* ============ Trigger Sensor Function ============ */
void trigger_sensor(void) {
    echo_state = 1;  // Set state to waiting for echo

    /* Send 10μs trigger pulse */
    GPIOA_BSRR = (1 << 0);   // PA0 HIGH
    delay_us(10);
    GPIOA_BSRR = (1 << 16);  // PA0 LOW
}

/* ============ System Clock Configuration ============ */
void SystemClock_Config(void) {
    /* Enable HSI */
    RCC_CR |= (1 << 0);
    while(!(RCC_CR & (1 << 1)));

    /* Configure PLL: 16MHz / 16 * 336 / 4 = 84 MHz */
    RCC_PLLCFGR = 0;
    RCC_PLLCFGR |= (16 << 0);
    RCC_PLLCFGR |= (336 << 6);
    RCC_PLLCFGR |= (1 << 16);
    RCC_PLLCFGR &= ~(1 << 22);

    /* Enable PLL */
    RCC_CR |= (1 << 24);
    while(!(RCC_CR & (1 << 25)));

    /* Configure Flash latency */
    FLASH_ACR |= (2 << 0);

    /* Configure bus prescalers */
    RCC_CFGR &= ~(0xF << 10);
    RCC_CFGR |= (4 << 10);
    RCC_CFGR &= ~(0x7 << 13);

    /* Select PLL as system clock */
    RCC_CFGR &= ~(0x3 << 0);
    RCC_CFGR |= (2 << 0);
    while((RCC_CFGR & (0x3 << 2)) != (2 << 2));
}

/* ============ GPIO Initialization ============ */
void GPIO_Init(void) {
    /* Enable GPIOA clock */
    RCC_AHB1ENR |= (1 << 0);

    /* Configure PA0 (Trigger) as output */
    GPIOA_MODER &= ~(0x3 << 0);
    GPIOA_MODER |= (1 << 0);
    GPIOA_OTYPER &= ~(1 << 0);
    GPIOA_OSPEEDR |= (0x3 << 0);
    GPIOA_PUPDR &= ~(0x3 << 0);

    /* Configure PA1 (Echo) as input - will be used by EXTI */
    GPIOA_MODER &= ~(0x3 << 2);
    GPIOA_PUPDR &= ~(0x3 << 2);

    /* Configure PA5 (LED) as output */
    GPIOA_MODER &= ~(0x3 << 10);
    GPIOA_MODER |= (1 << 10);
    GPIOA_OTYPER &= ~(1 << 5);
    GPIOA_OSPEEDR |= (0x3 << 10);
    GPIOA_PUPDR &= ~(0x3 << 10);
}

/* ============ Timer2 Initialization ============ */
void TIM2_Init(void) {
    /* Enable TIM2 clock */
    RCC_APB1ENR |= (1 << 0);

    /* Configure for 1MHz (1μs per tick) */
    TIM2_PSC = 84 - 1;
    TIM2_ARR = 0xFFFFFFFF;
    TIM2_CR1 |= (1 << 0);
}

/* ============ SysTick Initialization ============ */
void SysTick_Init(void) {
    SYST_RVR = 84000 - 1;
    SYST_CVR = 0;
    SYST_CSR |= (1 << 0);
    SYST_CSR |= (1 << 1);
    SYST_CSR |= (1 << 2);
}

/* ============ EXTI Initialization (PA1 Interrupt) ============ */
void EXTI_Init(void) {
    /* Enable SYSCFG clock (needed for EXTI configuration) */
    RCC_APB2ENR |= (1 << 14);

    /* Connect PA1 to EXTI1 line
     * EXTICR1 controls EXTI0-3
     * Bits 4-7 control EXTI1
     * 0000 = GPIOA
     */
    SYSCFG_EXTICR1 &= ~(0xF << 4);  // Clear bits 4-7
    SYSCFG_EXTICR1 |= (0 << 4);     // 0 = Port A

    /* Configure EXTI1 line */
    EXTI_IMR |= (1 << 1);   // Unmask EXTI1 (enable interrupt)
    EXTI_RTSR |= (1 << 1);  // Enable rising edge trigger
    EXTI_FTSR |= (1 << 1);  // Enable falling edge trigger

    /* Enable EXTI1 interrupt in NVIC
     * EXTI1 is IRQ #7, in ISER0 register
     */
    NVIC_ISER0 |= (1 << 7);
}

/* ============ Delay Functions ============ */
void delay_us(uint32_t us) {
    TIM2_CNT = 0;
    while(TIM2_CNT < us);
}

void delay_ms(uint32_t ms) {
    uint32_t start = milliseconds;
    while((milliseconds - start) < ms);
}

/* ============ Interrupt Handlers ============ */

/* SysTick Handler */
void SysTick_Handler(void) {
    milliseconds++;
}

/* EXTI1 Handler (PA1 - Echo Pin) */
void EXTI1_IRQHandler(void) {
    /* Check if EXTI1 triggered this interrupt */
    if(EXTI_PR & (1 << 1)) {
        /* Clear pending bit by writing 1 */
        EXTI_PR |= (1 << 1);

        /* Check current pin state */
        if(GPIOA_IDR & (1 << 1)) {
            /* Rising edge - Echo went HIGH */
            if(echo_state == 1) {
                start_time = TIM2_CNT;  // Record start time
                echo_state = 2;          // Now measuring
            }
        } else {
            /* Falling edge - Echo went LOW */
            if(echo_state == 2) {
                end_time = TIM2_CNT;    // Record end time

                /* Calculate pulse width and distance */
                uint32_t pulse_width;
                if(end_time > start_time) {
                    pulse_width = end_time - start_time;
                } else {
                    pulse_width = (0xFFFFFFFF - start_time) + end_time;
                }

                distance = pulse_width / 58;  // Convert to cm
                measurement_complete = 1;     // Signal completion
                echo_state = 0;               // Reset state
            }
        }
    }
}

/* Hard Fault Handler */
void HardFault_Handler(void) {
    while(1) {
        GPIOA_ODR ^= (1 << 5);
        for(volatile int i = 0; i < 100000; i++);
    }
}
