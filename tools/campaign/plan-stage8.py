"""Stage 8: find the settings that clear p99 at the *target slot* (New: 40 ms, Old: 50 ms) - headroom, not averages."""
import pathlib

p = pathlib.Path('tools/campaign/watch-24-7.ps1')
text = p.read_text(encoding='utf-8')

start = text.index('$plan = @(')
end = text.index('\n)\n', start) + 3

new = '''$plan = @(
  # Stage 8: headroom hunt. A 25 fps average is not 25 fps smooth: at ~40 ms of work the frame sits on the 2-vblank
  # boundary and a third of frames take three vblanks. The target is p99 under the slot, which needs the work at ~35 ms.
  # No preset measured so far is that light (the cheapest is 39.5), so these three walk down to find one that is.
  @{ n='tail-new-h28-5';  b='b202-profile'; o=$false; d=720; cfg='x_shots=0;draw_distance=28;detail=52;drive_distance=34;shadows=1;peds=5;traffic=5;x_framehist=1;w3d_bb=0' },
  @{ n='tail-new-h30-5';  b='b202-profile'; o=$false; d=720; cfg='x_shots=0;draw_distance=30;detail=55;drive_distance=30;shadows=1;peds=5;traffic=5;x_framehist=1;w3d_bb=0' },
  @{ n='tail-new-h32-10'; b='b202-profile'; o=$false; d=720; cfg='x_shots=0;draw_distance=32;detail=56;drive_distance=38;shadows=1;peds=10;traffic=10;x_framehist=1;w3d_bb=0' },
  # Stage 7 (kept): how close the Old lane can get to 25 when every compromise is allowed - draw distance at its floor,
  # then the far-entity throttles, against the measured 12/30/30 reference.
  @{ n='old-min10';       b='b202-old-profile'; o=$true; d=720; cfg='x_shots=0;draw_distance=10;detail=30;drive_distance=30;textures=full;shadows=0;peds=0;traffic=0;x_framehist=1;w3d_bb=0' },
  @{ n='old-min10-aggr';  b='b202-old-profile'; o=$true; d=720; cfg='x_shots=0;draw_distance=10;detail=30;drive_distance=30;textures=full;shadows=0;peds=0;traffic=0;far_ai=10;far_freeze=60;far_collision=10;x_framehist=1;w3d_bb=0' },
  @{ n='old-min10-hard';  b='b202-old-profile'; o=$true; d=720; cfg='x_shots=0;draw_distance=10;detail=30;drive_distance=30;textures=full;shadows=0;peds=0;traffic=0;far_ai=5;far_freeze=30;far_collision=5;x_framehist=1;w3d_bb=0' },
  @{ n='old-min12-ref';   b='b202-old-profile'; o=$true; d=720; cfg='x_shots=0;draw_distance=12;detail=30;drive_distance=30;textures=full;shadows=0;peds=0;traffic=0;x_framehist=1;w3d_bb=0' }
)
'''
text = text[:start] + new + text[end:]
p.write_text(text, encoding='utf-8', newline='')
print('stage 8 plan written (headroom hunt first)')
