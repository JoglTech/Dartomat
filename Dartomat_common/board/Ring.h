#ifndef DARTOMAT_COMMON_BOARD_RING_H
#define DARTOMAT_COMMON_BOARD_RING_H

namespace dartomat::common {

// Which ring of the board a dart landed in. Shared by the app (scoring)
// and the detection (position -> ring), and part of the wire protocol.
enum class Ring
{
    Miss,
    Single,
    Double,
    Treble,
    OuterBull,
    InnerBull
};

} // namespace dartomat::common

#endif // DARTOMAT_COMMON_BOARD_RING_H
