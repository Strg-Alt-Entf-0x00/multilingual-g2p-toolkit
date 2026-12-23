/**
 * @file app_main.c
 * @brief Entry point for Multilingual G2P Developer Console
 */

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

void mg2p_console_start(void);

void app_main(void)
{
    // Start Multilingual G2P console
    mg2p_console_start();
}

