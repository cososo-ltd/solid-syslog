/* A run on a board with nothing but its console - see BddTargetBoard.h.
 *
 * The board has nowhere to report an exit status, so a run starts with a
 * banner naming the image and the commit it was built from, and ends with an
 * exit line, carrying the status if it failed, and a halt. The devicetree
 * alias bdd-failed-led names the LED lit for a failure, so it shows with
 * nothing reading the console. */
#include "BddTargetBoard.h"

#include <zephyr/devicetree.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/init.h>
#include <zephyr/kernel.h>

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

enum
{
    EXIT_TEXT_BYTES = 32
};

static const char BANNER[] = "\r\nSolidSyslog BDD target on " BDD_TARGET_BOARD_NAME ", image " BDD_TARGET_BOARD_IMAGE
                             ", commit " BDD_TARGET_BOARD_BUILD_COMMIT "\r\n";
static const char EXIT_OK[] = "\r\nexit: ok\r\n";
static const char EXIT_FAILED_FORMAT[] = "\r\nexit: failed %d\r\n";

static const struct gpio_dt_spec failedLed = GPIO_DT_SPEC_GET(DT_ALIAS(bdd_failed_led), gpios);

static int ShowBanner(void);

/* First at its level, ahead of Zephyr's network configuration, which waits
 * for the link. Zephyr builds a section name from the priority, so it is
 * written as a number. */
SYS_INIT(ShowBanner, APPLICATION, 0);

static int ShowBanner(void)
{
    BddTargetBoard_ConsoleWrite(BANNER, strlen(BANNER));
    return 0;
}

/* A reset, from the probe or the board's button, starts the next run. */
void BddTargetBoard_Exit(int status)
{
    bool failed = status != 0;
    char text[EXIT_TEXT_BYTES] = {0};
    int formatted =
        failed ? snprintf(text, sizeof(text), EXIT_FAILED_FORMAT, status) : snprintf(text, sizeof(text), "%s", EXIT_OK);
    if (failed)
    {
        (void) gpio_pin_configure_dt(&failedLed, GPIO_OUTPUT_ACTIVE);
    }
    (void) irq_lock();
    if ((formatted > 0) && ((size_t) formatted < sizeof(text)))
    {
        BddTargetBoard_ConsoleWrite(text, (size_t) formatted);
    }
    for (;;)
    {
    }
}
