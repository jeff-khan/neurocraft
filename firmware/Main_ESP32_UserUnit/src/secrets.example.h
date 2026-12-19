// Copy this file to secrets.h (same folder) and set your own password.
// secrets.h is listed in .gitignore and must never be committed.
//
// This is only the FIRST-BOOT default. After that the password can be changed
// from the dashboard (Settings > Wi-Fi) and is kept in NVS. The Speaker Unit's
// secrets.h must contain the same password.
#pragma once
#define NC_DEFAULT_AP_PASSWORD "change-me-please"  // WPA2: 8..63 characters
