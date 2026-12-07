# Optional, neutral-by-default adjustment on the source version exercised here.
{ mutter }:
if !(builtins.elem mutter.version [ "50.4" "51.1" ]) || (mutter.zenosSdrHdrCorrection or false) then mutter else
mutter.overrideAttrs (old: {
  patches = (old.patches or [ ]) ++ (if mutter.version == "51.1" then [ ./patches/gnome51-sdr-grading.patch ] else [ ./patches/sdr-hdr-correction.patch ./patches/sdr-hdr-grading.patch ./patches/sdr-hdr-color-mixer.patch ./patches/sdr-hdr-brightness.patch ./patches/sdr-hdr-curve.patch ./patches/stage-view-backbuffer-reuse.patch ./patches/paint-target-introspection.patch ./patches/sdr-wide-gamut-white.patch ./patches/pointer-context.patch ]);
  passthru = (old.passthru or { }) // { zenosSdrHdrCorrection = true; };
})
