#pragma once
#include <cstdint>
#include <limits>

namespace mda_rack::project_recall {
// Serialized by the Processor's existing control mutex. Issue before any
// external stream callback. Newer invocations supersede older ones even if
// the newer load fails; failure leaves the last committed graph unchanged.
class Order {
    std::uint64_t latest{};
public:
    using Ticket=std::uint64_t;
    Ticket begin() noexcept {
        if(latest==std::numeric_limits<Ticket>::max())return 0;
        return ++latest;
    }
    bool current(Ticket ticket) const noexcept {return ticket!=0&&ticket==latest;}
};
}
