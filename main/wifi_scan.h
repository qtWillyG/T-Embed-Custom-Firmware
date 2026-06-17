// wifi_scan.h - passive WiFi network scanner module.
#pragma once

// Menu entry point. Scans for nearby access points and shows them in a
// scrollable list. Click = rescan, long-press = back to menu.
void wifi_scan_run(void);
