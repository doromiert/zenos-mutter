# ZenOS Mutter color adjustments

Optional per-output SDR corrections while the output remains HDR. Based on
GNOME Mutter 50.4. GNOME's original files retain their licenses and attribution:
Mutter is GPL-2.0-or-later, Clutter is LGPL-2.0-or-later (see COPYING files).

Apply `patches/sdr-hdr-correction.patch` after the 50.4 HDR metadata follow-up
35eda8a55e811aa0086fd2b5a33be9e5da9a0b72. It is independent of the touch-focus
fix used by ZenOS. The companion `sdr-hdr-correction-tests.patch` adds native CPU/GPU regression
tests in `color-state-transform`.

The `org.gnome.mutter sdr-hdr-corrections` setting is an array of
(connector, vendor, product, serial, curve exponent, saturation) tuples.
Default `[]` leaves all outputs unchanged. The curve and saturation defaults
are both 1.0. Matching uses all four output identity fields, and the profile
is applied only in HDR output mode. Changes update live, without restarting
apps or changing the output HDR mode.

Correction happens in linear source RGB before luminance/gamut conversion.
The appearance profile affects parameterized sRGB SDR sources without mastering
headroom. Parameterized wide-gamut SDR follows the same white/exposure scale,
while retaining its gamut and bypassing the sRGB appearance/mixer math. Black
stays fixed. PQ sources, HDR blending buffers and ICC-tagged sources bypass
correction. Native HDR scanout is not disqualified merely because the output has an SDR correction profile.

The `sdr-hdr-grading` setting extends this with Color Compare appearance profiles.
Its type is `a(ssssad)`: connector, vendor, product, serial and ten doubles in
this order: exposure (stops), contrast, gamma, saturation, shadows, red gain,
green gain, blue gain, SDR white (nits), hue (degrees). A matching profile replaces
the legacy curve/saturation pair. Inputs are validated against the preview's
slider ranges. An empty array leaves legacy behavior unchanged.

Grading follows the preview: encoded-sRGB contrast/shadow/gamma adjustment,
linear RGB exposure/gains and luminance-preserving saturation/hue. Negative
working-space channels survive until gamut conversion, permitting HDR output
beyond sRGB. SDR white is independently scaled without changing native HDR.
Profiles propagate into blending states; mastering headroom prevents repeated
grading. Native tests cover multiple profiles and neutral transitions,
independent reference values, CPU/GPU agreement and unchanged HDR pixels.

This is a user-controlled appearance adjustment, not a measured calibration
or a diagnosis of a monitor/firmware defect. It cannot selectively correct SDR
UI already merged into a single HDR app surface: applications should use SDR
parent surfaces and color-tagged HDR media subsurfaces for that case.

## Testing

`tests.nix` builds the companion tests against the patched Mutter package.
Alternatively build Mutter with `-Dtests=enabled -Dclutter_tests=true`, then run the
`color-state-transform` suite with Mutter's normal headless test environment.
New cases exercise multiple profile values, GPU versus CPU transforms through
HDR blending, and native HDR bypass. Hardware display appearance and HDR media
presentation still need end-to-end acceptance on the target monitor.

Verified locally with Mutter 50.4, GLib 2.88.3, and native AMD render nodes:
all seven color-state-transform cases pass, including actual HDR buffer/output
pixel equality with correction enabled and disabled. Personal display settings
and the interactive comparison GUI are intentionally outside this source repo.

## Offscreen effects and HDR

`paint-target-introspection.patch` exposes the existing paint-context target
color state to GJS with borrowed ownership. It changes API metadata only.
An SDR window actor can contain HDR subsurfaces: effects must retain the current
paint target encoding, not first flatten children into the actor's SDR space.
Rounded Window Corners Native uses this getter to avoid window-state-dependent
tone mapping, and chooses FP16 intermediates for HDR/linear paint targets.

The native rounded-corners fixture on GNOME Shell/Mutter50.4 reproduces the
old darkening (PQ gray148 becomes137 only while rounded); the corrected path
keeps gray bands identical when rounded, maximized and restored. This does not
establish appearance on every physical monitor.

## Six-color SDR mixer

`org.gnome.mutter sdr-hdr-color-mixer` is `a(ssssad)`, using the same exact
connector/vendor/product/serial identity and eighteen values. Band order is red,
yellow, green, cyan, blue, magenta; each band supplies hue (-30..30 degrees),
saturation (0..2, neutral1), brightness (-1..1 exposure stops, neutral0). Default
is empty, and a neutral profile has no effect. Finite values and exact length are
validated before applying. The existing ten-value grading API stays unchanged.

Weights use the source's encoded-sRGB hue with smooth transitions to neighboring
bands. Near-neutral saturation fades the adjustment out completely; red-only
adjustments preserve pure yellow and a neutral ramp. Hue/chroma use linear
Rec709-luminance-preserving UV rotation/scaling, with selective brightness in
stops. The mixer follows global grading, while its band selection uses the
original source color, so global hue/gain changes do not move selection bands.
Extended working RGB survives until destination conversion. This remains bounded
to parameterized sRGB SDR sources in HDR mode; native HDR/ICC/wide-gamut source
limitations of the earlier grading patch remain. There is no extra render pass.

All eleven native color-transform tests pass in the isolated Mesa26.1.8
surfaceless environment on Mutter50.4/GLib2.88.3. New cases check all six bands,
neutral transitions, CPU/GPU agreement, gray protection, red-versus-yellow
separation and actual HDR pixel bypass. This is technical verification, not a
physical monitor calibration or a new AMD-hardware test.

## Desktop brightness and grading

The grading white is relative to the output transfer function's nominal reference
(PQ203nits), before GNOME's reference-luminance factor. Capturing the already
brightness-adjusted white in the grading denominator cancelled the slider's
subsequent luminance mapping. Preserve this nominal baseline through HDR blend
states (whose own nominal white is80nits). At nominal brightness the accepted
profile is unchanged; lowering the desktop reference now scales graded SDR.
Native HDR still bypasses custom grading and retains ordinary Mutter behavior.
The regression test decodes PQ and checks the accepted +1EV/204.44nit profile at
reference factors1.0,0.5,0.2,1.0, alongside CPU/GPU pixels and dimmed-HDR bypass.
All13 native render tests pass in Mesa26.1.8 surfaceless/GLib2.88.3 on Mutter50.4.
The same named-PQ regression against the prior implementation fails at half
brightness:408.884nits versus expected204.44nits. Production build also passes.


## Per-monitor brightness-slider curves

`sdr-hdr-brightness-curves` is a neutral-by-default `a(ssssad)` setting:
connector/vendor/product/serial plus five nondecreasing finite reference-white
values between 1 and 1000 nits at slider percentages 0/25/50/75/100. The knots
interpolate linearly. Ref-white backlight raw targets are 10..210 in Mutter50.4;
the mapping converts that range to slider percentage before interpolation.
Invalid profiles are ignored; empty settings retain the previous behavior.

An enabled curve uses nominal output reference luminance for native HDR and
adjusts only eligible SDR's grading normalization, preserving the existing color
profile and exposure. The curve replaces its SDR-white parameter at render time;
exposure still applies afterwards. There is no extra pass, framebuffer, polling
loop or background application. Profiles follow exact monitor identities.

The curve helper tests exact knots, interpolation, independent profiles and
invalid inputs. All15 native Clutter transform tests pass on Mutter50.4 with
Mesa26.1.8/GLib2.88.3: source white1..1000 (plus accepted exposure) matches PQ
reference and CPU/GPU rendering; real HDR blend/output pixels are unchanged.
This is software verification, not measured monitor calibration.


## Brightness backbuffer reuse

Mutter50.4 discards its stage-view offscreen framebuffer whenever the color
state changes, including a ref-white brightness adjustment. A live Mesa26.1.8 /
AMDGPU trace on kernel6.18.48 showed198–296ms main-thread buffer allocations from
`on_ensure_offscreen_idle -> cogl_offscreen_new_from_formats -> amdgpu_bo_alloc`.
Repeated updates were associated with high VRAM/GTT residency. This allocation
path is upstream of the optional grading math and affects ungraded outputs too.

The stage view now reuses an existing buffer when its encoding requirement,
size, rotation-adjusted geometry and relevant onscreen format are compatible.
Color pipelines/uniforms still refresh and the view receives a full redraw.
Mapping removal still releases the offscreen; incompatible geometry/format still
allocates a replacement. There is no added buffer, polling or delayed brightness.

The native brightness test holds a framebuffer reference and asserts identity
across all eight curve transitions, alongside PQ values and CPU/GPU agreement.
All15 native rendering cases pass in Mesa26.1.8 surfaceless. Live desktop latency
and memory relief require loading the new compositor and are not inferred from
these software tests.

## Wide-gamut SDR reference white

Display P3 and BT2020 SDR buffers now follow the configured SDR white and
exposure, including the brightness-slider curve. They previously bypassed all
adjustment, making a pure P3 canvas much brighter than neighboring sRGB UI and
GTK-rendered clipped edges. The adjustment is a scalar in linear light, before
gamut conversion; it adds no clipping, render pass or extra buffer. Appearance
contrast/gamma/hue/mixer controls remain specific to sRGB, and native HDR and
ICC behavior is unchanged.

The regression compares P3/BT2020 white against independent 1–1000 nit targets
with exposure, rendered CPU/GPU common-gamut colors, and saturated CPU color
ratios. Extreme P3 primary conversion through Mutter's existing sRGB blend
buffer is outside this brightness fix; it is not asserted to match a direct
color conversion. An isolated GNOME Shell fixture additionally compares a
real Gnosis P3-only page, its clipped bottom, and an independent sRGB white.


## Read-only pointer context for desktop interpolation

`org.gnome.Mutter.DisplayConfig.GetPointerContext()` returns `(double refresh,
boolean captured)`. Refresh is the slowest active physical output under the
pointer (including mirrored outputs); zero means unknown. Captured follows
Mutter's active client pointer constraint, including Wayland locks/confinement
used for relative mouse input. It does not infer capture from app names or
fullscreen state. No coordinates or window identity are exposed.

`PointerContextChanged` reports monitor-rate or constraint transitions; repeated
motion within the same monitor emits no redundant D-Bus signal. Consumers must
bypass buffering when support/state is unavailable. Restarting a compositor is
not required for ordinary transitions, but installing this Mutter update needs
one GNOME relog to load its new implementation.

The `pointer-context-test.nix` fixture uses a private D-Bus session and headless
240Hz/120Hz monitors. It verifies both refresh rates and a real native Wayland
pointer lock/release, including notifications. Before injecting any virtual
input, it verifies the RemoteDesktop owner PID equals the compositor it just
launched. All test HOME/XDG directories are temporary. Tested with Mutter50.4,
GLib2.88.3 and Wayland1.25.0; this is protocol validation rather than acceptance
of a human game or physical monitor.
