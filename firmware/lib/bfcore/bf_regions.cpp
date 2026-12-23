#include "bf_regions.h"

namespace bf {

const std::vector<std::string>& knownRegions() {
  static const std::vector<std::string> v = {
      // Switzerland (meshcore.ch/regions)
      "ch", "ch-de", "ch-fr", "ch-it", "europe", "dach",
      // Austria (meshcore.at): country, west, Vorarlberg, Tyrol
      "at", "at-west", "at-vbg", "at-t",
      // neighbours and guesses for Liechtenstein
      "de", "it", "it-lo", "it-li", "eu", "li", "fl",
  };
  return v;
}

std::string regionLabel(const std::string& region) {
  return region.empty() ? std::string("ohne Region") : "Region " + region;
}

}  // namespace bf
