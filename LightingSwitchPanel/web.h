/* web.h - Web UI and JSON API. Handlers run in the AsyncTCP task and only validate, store and queue. */
#pragma once
void webBegin();
void webLoop();     // delayed reboot / factory reset
