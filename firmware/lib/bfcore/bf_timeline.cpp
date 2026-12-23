#include "bf_timeline.h"

namespace bf {

std::vector<TimelineEntry> buildTimeline(const std::vector<InMsg>& inbox, const std::vector<OutMsg>& outbox) {
  std::vector<TimelineEntry> out;
  out.reserve(inbox.size() + outbox.size());
  size_t i = inbox.size(), o = outbox.size();   // one past the next candidate, walking backwards
  while (i > 0 || o > 0) {
    bool take_sent;
    if (o == 0) take_sent = false;
    else if (i == 0) take_sent = true;
    else {
      const InMsg& in = inbox[i - 1];
      take_sent = in.from_prev_boot || outbox[o - 1].sent_uptime_s >= in.rx_uptime_s;
    }
    TimelineEntry e;
    e.sent = take_sent;
    e.index = take_sent ? --o : --i;
    out.push_back(e);
  }
  return out;
}

}  // namespace bf
