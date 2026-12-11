"""Replace the campaign plan with stage 4: the 30-minute soaks the validation matrix still lists as pending."""
import pathlib

p = pathlib.Path('tools/campaign/watch-24-7.ps1')
text = p.read_text(encoding='utf-8')

start = text.index('$plan = @(')
end = text.index('\n)\n', start) + 3

new = '''$plan = @(
  # Stage 4: the 30-minute soaks the validation matrix still lists as pending, on the shipped builds, at the measured
  # best settings. MAX_SECONDS=1800 builds; the harness deadline is 33 minutes so the run ends by itself.
  @{ n='soak-new-30';  b='b201-soak';        o=$false; d=1980; cfg='x_shots=0;x_preset=wide;w3d_bb=0' },
  @{ n='soak-old-30';  b='b201-old-profile'; o=$true;  d=1980; cfg='x_shots=0;draw_distance=22;detail=45;drive_distance=30;textures=low;shadows=0;peds=10;traffic=10;w3d_bb=0' },
  @{ n='soak-new-ctl'; b='b201-profile';     o=$false; d=720;  cfg='x_shots=0;x_preset=performance;w3d_bb=0' }
)
'''
text = text[:start] + new + text[end:]
p.write_text(text, encoding='utf-8', newline='')
print('stage 4 plan written')
