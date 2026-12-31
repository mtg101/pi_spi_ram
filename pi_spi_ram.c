// pi_spi_ram: hello world.
//
// Proves the build, the flashing and the messages work before any screen is wired:
// every half second it prints a counted line and switches the onboard LED over.

#include <stdio.h>

#include "pico/stdlib.h"
#include "pico/cyw43_arch.h"
#include "hardware/clocks.h"

int main(void) {
    stdio_init_all();

    // The Pico 2 W's onboard LED is on the wireless chip, not on a normal GPIO pin,
    // so the wireless chip has to be started before the LED can be used.
    bool led_ok = (cyw43_arch_init() == 0);

    uint32_t count = 0;
    bool led_on = false;

    while (true) {
        led_on = !led_on;
        if (led_ok) {
            cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, led_on);
        }

        printf("pi_spi_ram hello %lu: system clock %lu Hz, LED %s\n",
               (unsigned long)count,
               (unsigned long)clock_get_hz(clk_sys),
               led_ok ? (led_on ? "on" : "off") : "not available");
        count++;

        sleep_ms(500);
    }
}
