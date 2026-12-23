// Buschfunk – the conversation as one list (platform independent, testable on the PC)
//
// The display shows received and sent messages in one sequence, newest first. The node keeps
// them in two lists (inbox, outbox); this merges them by time.
#pragma once
#include <stddef.h>
#include <vector>
#include "bf_node.h"

namespace bf {

struct TimelineEntry {
  bool sent = false;    // true: index into the outbox, false: index into the inbox
  size_t index = 0;
};

// Merges inbox and outbox (both oldest first, as the node keeps them) into one list, NEWEST
// first. Order is by uptime stamp (InMsg::rx_uptime_s, OutMsg::sent_uptime_s). Received
// messages from before the last restart are older than everything from this run; the outbox
// does not survive a restart, so every sent message is from this run. With equal stamps the
// sent message counts as newer (it is usually the reply).
std::vector<TimelineEntry> buildTimeline(const std::vector<InMsg>& inbox, const std::vector<OutMsg>& outbox);

}  // namespace bf
