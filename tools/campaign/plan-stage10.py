"""Stage 10: smoothness by slot, not by average. A 20 fps cap quantises frames to 3 vblanks (60 ms), which the work
(~39.5 ms) fits inside with ~20 ms of slack - the opposite of the 40 ms boundary that produces the one-in-three 60 ms
frames today. If that tail collapses, "smooth 20" is a real option for anyone who prefers consistency to a 25 average.
"""
import pathlib

p = pathlib.Path('tools/campaign/watch-24-7.ps1')
text = p.read_text(encoding='utf-8')

start = text.index('$plan = @(')
end = text.index('\n)\n', start) + 3

new = '''$plan = @(
  # Stage 10: smoothness by slot. The 25 Hz cap puts ~39.5 ms of work against a 40 ms boundary, so a third of frames take
  # a third vblank. A 20 fps cap quantises to 3 vblanks (60 ms) with the same work inside 20 ms of slack. If the tail
  # collapses here, "smooth 20" is a genuine choice for anyone who values consistency over the 25 average.
  @{ n='smooth20-wide';  b='b202-profile'; o=$false; d=720; cfg='x_shots=0;x_preset=wide;fps_cap=20;x_framehist=1;w3d_bb=0' },
  @{ n='smooth20-h32';   b='b202-profile'; o=$false; d=720; cfg='x_shots=0;draw_distance=32;detail=56;drive_distance=38;shadows=1;peds=10;traffic=10;fps_cap=20;x_framehist=1;w3d_bb=0' }
)
'''
text = text[:start] + new + text[end:]
p.write_text(text, encoding='utf-8', newline='')
print('stage 10 plan written (smooth 20 by slot)')
