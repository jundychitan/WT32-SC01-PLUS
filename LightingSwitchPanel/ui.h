/*
 * ui.h - Touchscreen: switch tiles in pages, and an info page.
 *
 * Runs in its own FreeRTOS task, the only one that touches the display and touch controller. It polls
 * switches.h and redraws only what changed, so web UI changes appear without a restart.
 */
#pragma once
void uiBegin();     // init the display, offer the power-up factory reset, start the task
