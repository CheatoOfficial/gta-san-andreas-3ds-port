"""Stage 7: find the Old lane's floor with every compromise on the table."""
import pathlib

p = pathlib.Path('tools/campaign/watch-24-7.ps1')
text = p.read_text(encoding='utf-8')

start = text.index('$plan = @(')
end = text.index('\n)\n', start) + 3

new = '''$plan = @(
  # Stage 6: the tail. `x_framehist=1` (b202) logs p50/p90/p99/p99.9 and the share of frames over the 25 Hz budget, the
  # only honest way to answer "25 fps with no 1% drops" - the 120-frame means hide the spikes.
  @{ n='hist-new-wide';   b='b202-profile'; o=$false; d=720; cfg='x_shots=0;x_preset=wide;x_framehist=1;w3d_bb=0' },
  @{ n='hist-new-perf';   b='b202-profile'; o=$false; d=720; cfg='x_shots=0;x_preset=performance;x_framehist=1;w3d_bb=0' },
  @{ n='hist-old-18';     b='b202-old-profile'; o=$true; d=720; cfg='x_shots=0;draw_distance=18;detail=45;drive_distance=30;textures=full;mipmaps=1;shadows=0;peds=10;traffic=10;x_framehist=1;w3d_bb=0' },
  # Stage 7: how close the Old lane can get to 25 when every compromise is allowed. The cheapest measured configuration so
  # far is 12/30/30 empty at 43.98 ms (22.7 presents/s); these push the view to its documented floor (10) and add the
  # far-entity throttles, which were worse at the *default* settings on New but have never been tested at the floor here.
  @{ n='old-min10';       b='b202-old-profile'; o=$true; d=720; cfg='x_shots=0;draw_distance=10;detail=30;drive_distance=30;textures=full;shadows=0;peds=0;traffic=0;x_framehist=1;w3d_bb=0' },
  @{ n='old-min10-aggr';  b='b202-old-profile'; o=$true; d=720; cfg='x_shots=0;draw_distance=10;detail=30;drive_distance=30;textures=full;shadows=0;peds=0;traffic=0;far_ai=10;far_freeze=60;far_collision=10;x_framehist=1;w3d_bb=0' },
  @{ n='old-min10-hard';  b='b202-old-profile'; o=$true; d=720; cfg='x_shots=0;draw_distance=10;detail=30;drive_distance=30;textures=full;shadows=0;peds=0;traffic=0;far_ai=5;far_freeze=30;far_collision=5;x_framehist=1;w3d_bb=0' },
  @{ n='old-min12-ref';   b='b202-old-profile'; o=$true; d=720; cfg='x_shots=0;draw_distance=12;detail=30;drive_distance=30;textures=full;shadows=0;peds=0;traffic=0;x_framehist=1;w3d_bb=0' }
)
'''
text = text[:start] + new + text[end:]
p.write_text(text, encoding='utf-8', newline='')
print('stage 6 + 7 plan written')
