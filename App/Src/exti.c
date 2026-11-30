/******************************************************************************
 * exti.c
 *
 * GPIO EXTI callback -> per-pin, per-edge service routines.
 *
 * The STM32F1 HAL has ONE GPIO EXTI callback, HAL_GPIO_EXTI_Callback(). The
 * separate HAL_GPIO_EXTI_Rising_Callback() / _Falling_Callback() pair belongs
 * to the newer EXTI block (G0, G4, WL, ...), which keeps a pending bit per
 * edge. The F1 EXTI has one pending bit per line for both edges, so the only
 * way to tell which edge fired is to read the pin: high now means it rose.
 *
 * That read is taken a microsecond or so after the edge, so a pin that bounces
 * faster than that can be misread. Service routines that care (KEY) debounce
 * on the timing of EVERY edge, which is why both edges are enabled in CubeMX.
 *
 * This file stays in the build whatever the demo build switches say; the
 * services it calls compile to empty stubs when their feature is off.
 *
 * Porting back to a G0/G4: replace HAL_GPIO_EXTI_Callback() with the two HAL
 * edge callbacks, each calling its v_exti_*_edge() directly, and drop the pin
 * read.
 ******************************************************************************/

#include "device_config.h"
#include "led_blink.h"

/*============================================================================
 * PER-EDGE DISPATCH -- add a case per EXTI pin in use
 *==========================================================================*/

static void v_exti_rising_edge(uint16_t u16_gpio_pin)
{
    switch (u16_gpio_pin)
    {
        case KEY_Pin:
            v_led_blink_key_rising();
            break;

        default:
            break;
    }
}

static void v_exti_falling_edge(uint16_t u16_gpio_pin)
{
    switch (u16_gpio_pin)
    {
        case KEY_Pin:
            v_led_blink_key_falling();
            break;

        default:
            break;
    }
}

/*============================================================================
 * HAL CALLBACK (strong definition; overrides the weak stub in the HAL)
 *==========================================================================*/

// Called from HAL_GPIO_EXTI_IRQHandler() after it clears the pending bit.
// GPIO_Pin is the pin MASK (GPIO_PIN_0 = 0x0001), not the line number.

void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
    GPIO_TypeDef *p_x_port;

    // EXTI line n can be routed from any port's pin n (AFIO_EXTICR), so the
    // pin mask alone does not say which port to read.
    switch (GPIO_Pin)
    {
        case KEY_Pin:
            p_x_port = KEY_GPIO_Port;
            break;

        default:
            return;
    }

    if (HAL_GPIO_ReadPin(p_x_port, GPIO_Pin) == GPIO_PIN_SET)
    {
        v_exti_rising_edge(GPIO_Pin);
    }
    else
    {
        v_exti_falling_edge(GPIO_Pin);
    }
}
