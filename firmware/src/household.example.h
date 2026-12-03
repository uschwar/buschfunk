// =============================================================================
//  Buschfunk – settings for YOUR group of households
// =============================================================================
//  1. Copy this file and name the copy "household.h" (same folder).
//  2. Enter the password and names below.
//  3. Flash each device with its number:
//        pio run -e house1 -t upload     (device 1)
//        pio run -e house2 -t upload     (device 2)
//        pio run -e house3 -t upload     (device 3)
//
//  "household.h" is NOT committed to Git (it is listed in .gitignore) –
//  so the channel password stays with you.
//
//  Note: An older copy named "haushalt.h" with the former German setting names
//  (BF_KANAL_PASSWORT, BF_PARTNER, BF_TASTATUR, BF_SCHNELL_1 ...) is still accepted.
// =============================================================================
#pragma once

// Shared secret of all three devices. Whoever knows it can read and write along.
// Please choose a long sentence (at least 8 characters, better 20 or more; no umlauts needed).
#define BF_CHANNEL_PASSWORD "REPLACE-WITH-A-LONG-SECRET-SENTENCE"

// Device names (at most 16 characters, shown to the receiver as the sender).
#define BF_NAME_1 "Eigenhaus"
#define BF_NAME_2 "Elternhaus"
#define BF_NAME_3 "Bruderhaus"

// How many OTHER houses should confirm reception? (3 devices -> 2)
#define BF_PARTNERS 2

// Region ("scope") of the MeshCore community network. For Switzerland meshcore.ch recommends "ch".
// Empty ("") = no region. Must be the same on all devices! See docs/COMMUNITY-NETZ.md
#define BF_REGION "ch"

// Only for a repeater (pio run -e repeater_v2): name in the MeshCore node list and the password
// for remote administration with the MeshCore app. See docs/AUFBAU.md, "Repeater".
#define BF_REPEATER_NAME "Buschfunk Repeater"
#define BF_REPEATER_PASSWORD "REPLACE-WITH-AN-ADMIN-PASSWORD"

// Layout of the Bluetooth keyboard: "ch" (Switzerland), "de" (Germany) or "us"
#define BF_KEYBOARD_LAYOUT "ch"

// Quick messages for use without a keyboard (menu via the button on the device).
#define BF_QUICK_1 "Alles in Ordnung bei uns"
#define BF_QUICK_2 "Bitte meldet euch!"
#define BF_QUICK_3 "Wir brauchen Hilfe!"
#define BF_QUICK_4 "Wir kommen vorbei"
