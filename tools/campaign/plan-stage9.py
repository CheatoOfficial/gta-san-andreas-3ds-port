"""Stage 9: attack camera_show (6.57 ms/iteration, second largest) through the existing camera_reuse knob."""
import pathlib

p = pathlib.Path('tools/campaign/watch-24-7.ps1')
text = p.read_text(encoding='utf-8')

start = text.index('$plan = @(')
end = text.index('\n)\n', start) + 3

new = '''$plan = @(
  # Stage 9: the profile ranks camera_show at 6.57 ms per iteration - second only to render_scene - and the port already
  # has a knob for that work: `camera_reuse` is how far the camera may move before it redoes its wall check (default
  # 25 cm). If the check is being repeated needlessly, raising it buys real time; the risk is the camera clipping through
  # a wall for a moment, which the owner can judge on hardware. Control is hist-new-wide (36/60/42, 10/10, 39-40 ms).
  @{ n='cam-reuse-100'; b='b202-profile'; o=$false; d=720; cfg='x_shots=0;x_preset=wide;camera_reuse=100;x_framehist=1;w3d_bb=0' },
  @{ n='cam-reuse-300'; b='b202-profile'; o=$false; d=720; cfg='x_shots=0;x_preset=wide;camera_reuse=300;x_framehist=1;w3d_bb=0' },
  @{ n='cam-reuse-600'; b='b202-profile'; o=$false; d=720; cfg='x_shots=0;x_preset=wide;camera_reuse=600;x_framehist=1;w3d_bb=0' }
)
'''
text = text[:start] + new + text[end:]
p.write_text(text, encoding='utf-8', newline='')
print('stage 9 plan written (camera_reuse)')
