#ifndef ROMANIAN_WHIST_SEAT_H
#define ROMANIAN_WHIST_SEAT_H

namespace romanian_whist
{
// Which chair at the table, counted from 0 in the order players were added. A
// value, so a Round or a Trick can hold one and a client can be handed one
// without access to the Player it names, and without pulling PlayerList into
// every header that needs to say who did something.
//
// A struct and not an alias for unsigned int, because a seat travels next to
// counts that look like it and a swapped argument must not compile. `index` is
// public because a seat is an index.
struct Seat
{
    unsigned int index;

    explicit constexpr Seat(unsigned int _index) : index(_index) {}
};

constexpr bool operator==(Seat left, Seat right)
{
    return left.index == right.index;
}

constexpr bool operator!=(Seat left, Seat right)
{
    return left.index != right.index;
}

} // namespace romanian_whist

#endif
