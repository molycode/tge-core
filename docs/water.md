# A sea's waves

`TgeWater` holds what a sea's waves are, for whoever draws them and whoever asks how high they stand. The two must agree, so
both read one table.

| | |
|---|---|
| `SWaves` | what the water brings: open water the wind has blown over, depth, swell, choppiness, seed. The wind is the world's (`Tge::Wind::SWind`) |
| `BuildBand` | the waves of one band at time 0, as a renderer's transform takes them, and what they amount to on average |
| `GetLoopFraction` | a time as 2^-32 of the loop. A wave's turns times that, wrapped at 32 bits, is its phase, exact however long a game runs |
| `DescribeShallows` | what each depth of water leaves of the waves, and how many of them break |
| `CWaveField` | the height at a place, on the CPU |
| `CWaveMotion` | the same with the water's speed, for who goes on in equal steps: the next step's waves are made ahead by a job, so that it waits microseconds for them and not most of a millisecond |

## The bands

The sea is the sum of four square patches that repeat, 2000, 288, 42 and 6 m wide, **the same for every wind**: a wind that changes then changes
the waves' heights and nothing else. Each wave belongs to one patch, which hands over to the next at six waves across it (48, 7 and 1 m).
A wave's random numbers are hashed from the wave itself, so another resolution is the same sea with more or fewer waves.

- Height and slopes agree with the integrated spectrum to some percent. Worst is a peak on a handover with the wind along an axis of the grid: 3.5 % of the height.
- **Real waves do not fold**: at a choppiness of 1 the surface turns over nowhere, not at 18 m/s.
- The spread of the shift's Jacobian about 1 is the choppiness times the square root of the slope variance, so it needs no simulation.

## The formulas, as implemented

SI units, angles in radians. The spectrum is TMA with Donelan-Banner's spreading and Horvath's swell ("Empirical Directional Wave Spectra for Computer
Graphics", 2015). **Several are misprinted in their sources**: compare with these, not with the papers.

```
w^2     = (g k + (s/rho) k^3) tanh(k h)                         s = 0.074 N/m, rho = 1000
alpha   = 0.076 (U^2 / (F g))^0.22
wp      = 22 (g^2 / (U F))^(1/3)                                the cube root is missing in Horvath's print
r       = exp(-(w - wp)^2 / (2 c^2 wp^2))                       c = 0.07 up to wp, 0.09 above
S       = alpha g^2 / w^5 exp(-1.25 (wp/w)^4) 3.3^r Phi(w sqrt(h/g))
Phi(x)  = x^2/2 up to 1;  1 - (2-x)^2/2 up to 2;  1 above       Horvath's print falls again past 2
dw/dk   = [(g + 3 (s/rho) k^2) tanh(kh) + h (g k + (s/rho) k^3) / cosh^2(kh)] / (2 w)      his eq. 62 is wrong
S(kx,kz) = S D(theta) (dw/dk) / k
h0(k)   = 1/2 (xi1 + i xi2) sqrt(S(kx,kz)) 2 pi / L
h(k,t)  = h0(k) exp(-iwt) + conj(h0(-k)) exp(+iwt)              Tessendorf's signs make the waves run against the wind
shift   = sum of +i k/|k| h(k,t) exp(ik.x)                      with a positive choppiness; the other sign blunts the crests
```

## The shallows

`DescribeShallows` gives each band's share of its height out at sea in 64 steps of depth, closer together the shallower it is. A renderer and
`CWaveField` both read them, so what is drawn by a beach is what a game is told.

```
r(band, d) = sqrt( sum S(w) Phi(w sqrt(d/g)) / sum S(w) Phi(w sqrt(h/g)) )       over the band's own waves; h is the depth they rose in
Hm(d)   = 0.88 / kp tanh(0.8 kp d / 0.88)                       the most a wave stands in it; Battjes and Janssen, 1978
(1 - Q) / -ln Q = (Hrms / Hm)^2                                 Q: the share of the waves that break, all past 1; Hrms: out at sea
R       = 0.043 sqrt(Hs L0)                                     how far waves run up a flat beach; Stockdon and others, 2006
```

- **The waves end above the level, not at it** (`reach`). Ended at the level, the water's edge would stand still. From
  `R (1 + 1 / 0.8)` up there are none, by which the crests of two waves in a hundred just come up to R. A depth is therefore told from there: at
  rest the ground may be dry and its depth below 0.
- The heights agree with the integrated spectrum in 10 m and 3 m of water within 5 %.
- **How many break is asked of the waves as they come in**, not of what the depth has left of them, which counts next to none as broken at the
  water's edge. Where they stand higher than Hm they are held to it.
- **Left out**: a wave keeps its length and its heading as it comes in, and does not grow before it breaks.

## The height at a place

`CWaveField` evaluates the three widest patches at 128^2, which holds every wave longer than a metre. The waves also move the water sideways, so the
height at a place is that of the water whose shift ends there, found in four rounds. Against the waves summed one by one it is within 3 cm at 8 m/s.

- **By a shore, ask with the depth of the water there.** The field knows no ground.
- **How fast the water is** the displacements of two fields a moment apart say, asked where the water at a place rests (`FindRestingPlace`).
- **`CWaveMotion` does both for who goes on in equal steps**, such as a physics world. It holds the waves of three steps and has the next ones made by a job while the step that now is goes on, so a step waits some
  microseconds for them in place of 0.8 ms. If the job has not run yet the step makes them itself, and if the time jumps all are made anew: the numbers are the same either way, and the same as those of a `CWaveField`.
- **A cubic B-spline reads the grid**, its prefilter multiplied into the spectrum, where it costs nothing. Catmull-Rom was 7 cm off: the shortest waves are three grid places long.
- **The same on every machine, to the bit**, so that what floats is: its sines and cosines are Core's own (`tge/math/sin_cos.hpp`), and no compiler may draw a product and a sum
  together (`TGE_CORE_SAME_FLOATS`). With the C library's, half of the heights differed between Linux and the web, by 6 um at most. The spectrum still asks the C library for powers and logarithms, in double
  precision: of 2.9 million floats made of them none differed between the two. `WaveField.TheSeaIsTheSameOnEveryMachine` holds it, by GCC, Clang and on the web; nobody has run it on Windows.
- A release build on one core of a Ryzen desktop: 0.75 ms for a new time, 0.3 us for a height, 8 ms for a new wind.
