// Buschfunk – MeshCore region names in use around Switzerland (platform independent)
//
// MeshCore repeaters forward a flood packet with a region code ("transport code") only if they
// know that region, and many drop packets without a region (meshcore.ch: region "*" = flood
// denied). These names come from the community pages (meshcore.ch/regions, meshcore.at) and are
// used to recognise the region of a packet we hear (log: "Region at-vbg" instead of a code).
#pragma once
#include <string>
#include <vector>

namespace bf {

// Region names to recognise in received packets (without '#')
const std::vector<std::string>& knownRegions();

// "Region ch" / "ohne Region"
std::string regionLabel(const std::string& region);

}  // namespace bf
