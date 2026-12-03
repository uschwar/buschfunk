// Buschfunk – settings for the repeater variant (env repeater_v2 / _v3 / _v4)
//
// The repeater is MeshCore's unmodified "simple_repeater" from the pinned MeshCore version. This
// header is force-included into that build (platformio.ini: -include) and only supplies the
// defaults: name, admin password and region from household.h. Radio parameters come from
// platformio.ini (LORA_FREQ ...), the same as for the house devices.
#pragma once

#if __has_include("household.h")
  #include "household.h"
#elif __has_include("haushalt.h")
  #include "haushalt.h"
#endif

// Name in the MeshCore node lists and apps (at most 31 characters)
#ifndef BF_REPEATER_NAME
  #define BF_REPEATER_NAME "Buschfunk Repeater"
#endif
// Password for remote administration with the MeshCore app. Please change it in household.h.
#ifndef BF_REPEATER_PASSWORD
  #define BF_REPEATER_PASSWORD "password"
#endif
#ifndef BF_REGION
  #define BF_REGION "ch"
#endif

#define ADVERT_NAME BF_REPEATER_NAME
#define ADMIN_PASSWORD BF_REPEATER_PASSWORD
// Region the repeater uses for its own packets and always forwards (MeshCore: "region def")
#define DEFAULT_FLOOD_SCOPE_NAME BF_REGION
