"""Stage 6: measure the frame-time tail (1% / 0.1% lows), not the average."""
import pathlib

p = pathlib.Path('tools/campaign/watch-24-7.ps1')
text = p.read_text(encoding='utf-8')

start = text.index('$plan = @(')
end = text.index('\n)\n', start) + 3

new = '''$plan = @(
  # Stage 6: the tail. `x_framehist=1` (b202) logs p50/p90/p99/p99.9 and the share of frames over the 25 Hz budget every
  # 600 frames, which is the only honest way to answer "25 fps with no 1% drops" - the 120-frame means hide the spikes.
  @{ n='hist-new-wide'; b='b202-profile';     o=$false; d=720; cfg='x_shots=0;x_preset=wide;x_framehist=1;w3d_bb=0' },
  @{ n='hist-new-perf'; b='b202-profile';     o=$false; d=720; cfg='x_shots=0;x_preset=performance;x_framehist=1;w3d_bb=0' },
  @{ n='hist-new-view32'; b='b202-profile';   o=$false; d=720; cfg='x_shots=0;draw_distance=32;detail=56;drive_distance=38;shadows=1;peds=10;traffic=10;x_framehist=1;w3d_bb=0' },
  @{ n='hist-old-18';   b='b202-old-profile'; o=$true;  d=720; cfg='x_shots=0;draw_distance=18;detail=45;drive_distance=30;textures=full;mipmaps=1;shadows=0;peds=10;traffic=10;x_framehist=1;w3d_bb=0' },
  @{ n='hist-old-14';   b='b202-old-profile'; o=$true;  d=720; cfg='x_shots=0;draw_distance=14;detail=45;drive_distance=30;textures=full;mipmaps=1;shadows=0;peds=10;traffic=10;x_framehist=1;w3d_bb=0' }
)
'''
text = text[:start] + new + text[end:]
p.write_text(text, encoding='utf-8', newline='')
print('stage 6 plan written (frame-time tail)')
