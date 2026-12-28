# The world's wind

`TgeWind` holds how one wind blows at every place and time, for whoever draws what moves in it and whoever asks for it on the
CPU. The two must agree, so both read one moment and the same numbers.

| | |
|---|---|
| `SWind` | the wind: heading, speed, gustiness. One for a whole world, and whatever moves in it asks for a share of this one |
| `CWindClock` | the wind through time |
| `SWindMoment` | the wind at one moment: 40 bytes from which it follows everywhere, for a shader or another machine |
| `GetVelocity` | m/s at a place |
| `GetMaxSpeed` | what it is nowhere faster than, for whoever needs bounds |
| `gusts.hpp` | the numbers a shader that tells the same wind has to repeat |

The ground, walls and heights do not change it, and it does not turn round corners.

## The gusts

A gust passes a place much as it stands: what one spot sees in time is what lies along the wind at one moment (Taylor's frozen
turbulence). So the gusts are a fixed pattern in the ground's plane that the wind carries along, and a moment is no more than how
far it has carried them.

- **Three lattices of random velocities**, 64, 16 and 4 m between their places, blended with a quintic so that a gust begins and
  ends without a jerk. Each is a quarter as wide as the last, and by the inertial range's 1/3 power 4^(1/3) times weaker.
- **The small ones fall behind**, at 0.9 and 0.8 of the wind's speed. Else the pattern would stand still in itself, and a field of grass would show it.
- **They repeat after 16384 m**, a power of two that every spacing divides, so that a float holds the way to 1 mm however long a
  world runs and there is no seam where it starts again.

## The numbers

A lattice's corner is even from -1 to 1, a variance of 1/3. Between corners the blend takes some of that: with `s` the quintic,
the mean of `(1-s)^2 + s^2` is 181/231 along each axis, so a lattice's variance is `1/3 (181/231)^2 = 0.20465`.

```
w16 = w64 / 4^(1/3)       w4 = w16 / 4^(1/3)
(w64^2 + w16^2 + w4^2) 0.20465 = 1        ->        1.773050, 1.116951, 0.703635
```

So the gusts' standard deviation along the wind is the gustiness times its speed. Across the wind it is 0.8 of that and upwards 0.5,
as near the ground. The mean over time is the wind itself.

The most, with every corner of all three at its end, is 3.59 standard deviations: `GetMaxSpeed`.

## A wind that changes

`CWindClock` adds up the way the wind has blown. Speed times time would not do: a wind that rises from 5 to 6 m/s after an hour
would throw its gusts 3.6 km ahead in one frame.

- `carried` is that way for each size, along x and z. `way` is its length whichever way it blew, for what flutters in it: a leaf's
  turns are `way` over some metres, and so quicker in a gust.
- Two clocks agree where the wind has changed at the same times on both. `Restart` makes one forget its changes, which is how two
  machines, or two runs of one picture, begin alike.

## A mirror in a shader

tge-renderer's `tge_wind.glsl` is one, held to `GetVelocity` by its tests. The hash is of 32 bits: the corner's x and z within
the repeat in 12 bits each, then the size's index in the upper 8. Its three 10-bit parts are the corner's velocity.
