/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Ultrasonic sensor LED control - BARE METAL
  * @details        : NO external dependencies - works in empty project
  *                   Direct register access only
  *
  * Connections:
  * PA0 - HC-SR04 Trigger
  * PA1 - HC-SR04 Echo
  * PA5 - LED (+ 220Ω resistor to LED anode, cathode to GND)
  ******************************************************************************
  */

#include <stdint.h>

/* ============ STM32F446 Register Definitions ============ */

/* RCC (Reset and Clock Control) Registers */
#define RCC_BASE            0x40023800UL
#define RCC_CR              (*(volatile uint32_t *)(RCC_BASE + 0x00))
#define RCC_PLLCFGR         (*(volatile uint32_t *)(RCC_BASE + 0x04))
#define RCC_CFGR            (*(volatile uint32_t *)(RCC_BASE + 0x08))
#define RCC_AHB1ENR         (*(volatile uint32_t *)(RCC_BASE + 0x30))
#define RCC_APB1ENR         (*(volatile uint32_t *)(RCC_BASE + 0x40))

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

/* TIM2 Registers (32-bit timer) */
#define TIM2_BASE           0x40000000UL
#define TIM2_CR1            (*(volatile uint32_t *)(TIM2_BASE + 0x00))
#define TIM2_PSC            (*(volatile uint32_t *)(TIM2_BASE + 0x28))
#define TIM2_ARR            (*(volatile uint32_t *)(TIM2_BASE + 0x2C))
#define TIM2_CNT            (*(volatile uint32_t *)(TIM2_BASE + 0x24))

/* SysTick Registers */
#define SYST_CSR            (*(volatile uint32_t *)(0xE000E010UL))
#define SYST_RVR            (*(volatile uint32_t *)(0xE000E014UL))
#define SYST_CVR            (*(volatile uint32_t *)(0xE000E018UL))

/* System Control Block */
#define SCB_VTOR            (*(volatile uint32_t *)(0xE000ED08UL))

/* ============ Global Variables ============ */
volatile uint32_t milliseconds = 0;

/* ============ Function Prototypes ============ */
void SystemClock_Config(void);
void GPIO_Init(void);
void TIM2_Init(void);
void SysTick_Init(void);
void delay_ms(uint32_t ms);
void delay_us(uint32_t us);
uint16_t HCSR04_Read(void);

/* ============ Main Function ============ */
int main(void) {
    uint16_t distance;

    /* Initialize system */
    SystemClock_Config();
    GPIO_Init();
    TIM2_Init();
    SysTick_Init();

    /* Main loop */
    while(1) {
        /* Read distance from sensor */
        distance = HCSR04_Read();

        /* Simple test: ANY detection turns LED ON */
        if(distance > 0 && distance < 300) {  // Valid range: 2-200cm
            GPIOA_BSRR = (1 << 5);      // Turn LED ON
            delay_ms(1000);             // Keep on for 1 second
        } else {
            GPIOA_BSRR = (1 << 21);     // Turn LED OFF
        }

        delay_ms(100);
    }
}

/* ============ System Clock Configuration ============ */
void SystemClock_Config(void) {
    /* Enable HSI (16 MHz internal oscillator) */
    RCC_CR |= (1 << 0);  // HSION = 1
    while(!(RCC_CR & (1 << 1)));  // Wait for HSIRDY

    /* Configure PLL: 16MHz HSI / 16 * 336 / 4 = 84 MHz */
    RCC_PLLCFGR = 0;
    RCC_PLLCFGR |= (16 << 0);     // PLLM = 16
    RCC_PLLCFGR |= (336 << 6);    // PLLN = 336
    RCC_PLLCFGR |= (0 << 16);     // PLLP = 2 (00 = /2, but we use /4)
    RCC_PLLCFGR |= (1 << 16);     // PLLP = 4 (01 = /4)
    RCC_PLLCFGR &= ~(1 << 22);    // PLLSRC = HSI

    /* Enable PLL */
    RCC_CR |= (1 << 24);  // PLLON = 1
    while(!(RCC_CR & (1 << 25)));  // Wait for PLLRDY

    /* Configure Flash latency for 84MHz */
    FLASH_ACR |= (2 << 0);  // 2 wait states

    /* Configure bus prescalers */
    RCC_CFGR &= ~(0xF << 10);     // Clear PPRE1
    RCC_CFGR |= (4 << 10);        // APB1 = /2 (100 = /2)
    RCC_CFGR &= ~(0x7 << 13);     // APB2 = /1

    /* Select PLL as system clock */
    RCC_CFGR &= ~(0x3 << 0);      // Clear SW
    RCC_CFGR |= (2 << 0);         // SW = PLL (10)
    while((RCC_CFGR & (0x3 << 2)) != (2 << 2));  // Wait for SWS = PLL
}

/* ============ GPIO Initialization ============ */
void GPIO_Init(void) {
    /* Enable GPIOA clock */
    RCC_AHB1ENR |= (1 << 0);  // GPIOAEN = 1

    /* Configure PA0 (Trigger) as output */
    GPIOA_MODER &= ~(0x3 << 0);   // Clear mode bits
    GPIOA_MODER |= (1 << 0);      // Output mode (01)
    GPIOA_OTYPER &= ~(1 << 0);    // Push-pull
    GPIOA_OSPEEDR |= (0x3 << 0);  // High speed
    GPIOA_PUPDR &= ~(0x3 << 0);   // No pull-up/down

    /* Configure PA1 (Echo) as input */
    GPIOA_MODER &= ~(0x3 << 2);   // Input mode (00)
    GPIOA_PUPDR &= ~(0x3 << 2);   // No pull-up/down

    /* Configure PA5 (LED) as output */
    GPIOA_MODER &= ~(0x3 << 10);  // Clear mode bits
    GPIOA_MODER |= (1 << 10);     // Output mode (01)
    GPIOA_OTYPER &= ~(1 << 5);    // Push-pull
    GPIOA_OSPEEDR |= (0x3 << 10); // High speed
    GPIOA_PUPDR &= ~(0x3 << 10);  // No pull-up/down
}

/* ============ Timer2 Initialization (for microsecond delays) ============ */
void TIM2_Init(void) {
    /* Enable TIM2 clock */
    RCC_APB1ENR |= (1 << 0);  // TIM2EN = 1

    /* Configure timer for 1MHz (1μs per tick)
     * APB1 timer clock = 84 MHz
     * Prescaler = 84 - 1 = 83
     */
    TIM2_PSC = 84 - 1;           // Prescaler
    TIM2_ARR = 0xFFFFFFFF;       // Max auto-reload (32-bit)
    TIM2_CR1 |= (1 << 0);        // Enable counter (CEN = 1)
}

/* ============ SysTick Initialization (for millisecond delays) ============ */
void SysTick_Init(void) {
    /* Configure SysTick for 1ms interrupts
     * SysTick clock = 84MHz
     * Reload value = 84000 - 1 (for 1ms at 84MHz)
     */
    SYST_RVR = 84000 - 1;        // Reload value
    SYST_CVR = 0;                // Clear current value
    SYST_CSR |= (1 << 0);        // Enable SysTick (ENABLE = 1)
    SYST_CSR |= (1 << 1);        // Enable interrupt (TICKINT = 1)
    SYST_CSR |= (1 << 2);        // Use processor clock (CLKSOURCE = 1)
}

/* ============ Microsecond Delay ============ */
void delay_us(uint32_t us) {
    TIM2_CNT = 0;                // Reset counter
    while(TIM2_CNT < us);        // Wait
}

/* ============ Millisecond Delay ============ */
void delay_ms(uint32_t ms) {
    uint32_t start = milliseconds;
    while((milliseconds - start) < ms);
}

/* ============ HC-SR04 Distance Reading ============ */
uint16_t HCSR04_Read(void) {
    uint32_t timeout;
    uint32_t start_time, end_time, pulse_width;
    uint16_t distance;

    /* Send 10μs trigger pulse on PA0 */
    GPIOA_BSRR = (1 << 0);       // Set PA0 high
    delay_us(10);
    GPIOA_BSRR = (1 << 16);      // Set PA0 low (bit 16 = reset bit 0)

    /* Wait for echo pin (PA1) to go HIGH */
    timeout = milliseconds;
    while((GPIOA_IDR & (1 << 1)) == 0) {
        if((milliseconds - timeout) > 50) {
            return 0;  // Timeout
        }
    }

    /* Record start time */
    start_time = TIM2_CNT;

    /* Wait for echo pin to go LOW */
    timeout = milliseconds;
    while((GPIOA_IDR & (1 << 1)) != 0) {
        if((milliseconds - timeout) > 50) {
            return 0;  // Timeout
        }
    }

    /* Record end time */
    end_time = TIM2_CNT;

    /* Calculate pulse width in microseconds */
    if(end_time > start_time) {
        pulse_width = end_time - start_time;
    } else {
        pulse_width = (0xFFFFFFFF - start_time) + end_time;
    }

    /* Calculate distance in cm
     * Speed of sound = 343 m/s = 0.0343 cm/μs
     * Distance = (pulse_width * 0.0343) / 2
     * Distance = pulse_width / 58
     */
    distance = pulse_width / 58;

    return distance;
}

/* ============ Interrupt Handlers ============ */

/* SysTick interrupt handler (called every 1ms) */
void SysTick_Handler(void) {
    milliseconds++;
}

/* Hard Fault handler */
void HardFault_Handler(void) {
    /* Blink LED rapidly on error */
    while(1) {
        GPIOA_ODR ^= (1 << 5);   // Toggle LED
        for(volatile int i = 0; i < 100000; i++);
    }
}

/* Note: Default_Handler and other weak handlers are already defined in startup file */
