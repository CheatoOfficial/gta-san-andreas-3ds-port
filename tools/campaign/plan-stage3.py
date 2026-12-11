"""Replace the campaign plan with stage 3: the shipped builds, and the Old lane's unmeasured curves."""
import pathlib

p = pathlib.Path('tools/campaign/watch-24-7.ps1')
text = p.read_text(encoding='utf-8')

start = text.index('$plan = @(')
end = text.index('\n)\n', start) + 3

new_plan = '''$plan = @(
  # Stage 3: the shipped builds only (b201 New profile, b201 Old-lane build), and the Old lane's curves, which have
  # never been walked. Explicit keys everywhere; x_preset overrides the six keys it names.
  @{ n='b201-ctl-perf';   b='b201-profile'; o=$false; d=720; cfg='x_shots=0;x_preset=performance;w3d_bb=0' },
  @{ n='b201-view34';     b='b201-profile'; o=$false; d=720; cfg='x_shots=0;draw_distance=34;detail=58;drive_distance=40;shadows=1;peds=10;traffic=10;w3d_bb=0' },
  @{ n='b201-view32';     b='b201-profile'; o=$false; d=720; cfg='x_shots=0;draw_distance=32;detail=56;drive_distance=38;shadows=1;peds=10;traffic=10;w3d_bb=0' },
  @{ n='old2-pop10';      b='b201-old-profile'; o=$true; d=720; cfg='x_shots=0;draw_distance=18;detail=45;drive_distance=30;textures=low;shadows=0;peds=10;traffic=10;w3d_bb=0';
     build='build-b201-old-route.sh'; needs='ps2rc-sa-b201-old-profile-emulator-only.cxi' },
  @{ n='old2-pop15';      b='b201-old-profile'; o=$true; d=720; cfg='x_shots=0;draw_distance=18;detail=45;drive_distance=30;textures=low;shadows=0;peds=15;traffic=15;w3d_bb=0';
     build='build-b201-old-route.sh'; needs='ps2rc-sa-b201-old-profile-emulator-only.cxi' },
  @{ n='old2-pop25';      b='b201-old-profile'; o=$true; d=720; cfg='x_shots=0;draw_distance=18;detail=45;drive_distance=30;textures=low;shadows=0;peds=25;traffic=25;w3d_bb=0';
     build='build-b201-old-route.sh'; needs='ps2rc-sa-b201-old-profile-emulator-only.cxi' },
  @{ n='old2-view22';     b='b201-old-profile'; o=$true; d=720; cfg='x_shots=0;draw_distance=22;detail=45;drive_distance=30;textures=low;shadows=0;peds=10;traffic=10;w3d_bb=0';
     build='build-b201-old-route.sh'; needs='ps2rc-sa-b201-old-profile-emulator-only.cxi' },
  @{ n='old2-view26';     b='b201-old-profile'; o=$true; d=720; cfg='x_shots=0;draw_distance=26;detail=45;drive_distance=30;textures=low;shadows=0;peds=10;traffic=10;w3d_bb=0';
     build='build-b201-old-route.sh'; needs='ps2rc-sa-b201-old-profile-emulator-only.cxi' }
)
'''
text = text[:start] + new_plan + text[end:]
p.write_text(text, encoding='utf-8', newline='')
print('plan replaced with stage 3')
