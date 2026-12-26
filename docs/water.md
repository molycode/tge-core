# A sea's waves

`TgeWater` holds what a sea's waves are, for whoever draws them and whoever asks how high they stand. The two must agree, so
both read one table.

| | |
|---|---|
| `SWaves` | what the water brings: open water the wind has blown over, depth, swell, choppiness, seed. The wind is the world's (`Tge::Wind::SWind`) |
| `BuildBand` | the waves of one band at time 0, as a renderer's transform takes them, and what they amount to on average |
| `GetLoopFraction` | a time as 2^-32 of the loop. A wave's turns times that, wrapped at 32 bits, is its phase, exact however long a game runs |
| `CWaveField` | the height at a place, on the CPU |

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

## The height at a place

`CWaveField` evaluates the three widest patches at 128^2, which holds every wave longer than a metre. The waves also move the water sideways, so the
height at a place is that of the water whose shift ends there, found in four rounds. Against the waves summed one by one it is within 3 cm at 8 m/s.

- **A cubic B-spline reads the grid**, its prefilter multiplied into the spectrum, where it costs nothing. Catmull-Rom was 7 cm off: the shortest waves are three grid places long.
- A release build on one core of a Ryzen desktop: 0.75 ms for a new time, 0.3 us for a height, 8 ms for a new wind.
