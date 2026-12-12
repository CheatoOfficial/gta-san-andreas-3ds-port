"""Stage 5: refine the Old lane. The band matters more than the frame time there, and only three view points exist."""
import pathlib

p = pathlib.Path('tools/campaign/watch-24-7.ps1')
text = p.read_text(encoding='utf-8')

start = text.index('$plan = @(')
end = text.index('\n)\n', start) + 3

new = '''$plan = @(
  # Stage 5: Old-lane refinements. Its frame time hides what it draws, so every row also has to be read against the
  # static-cut band in session.log. Questions: does a shorter view relax the band further (more buildings), can Old
  # afford a small crowd at 5/5, is full texture resolution free there like it is on New, and do mipmaps cost anything.
  @{ n='old3-view14';   b='b201-old-profile'; o=$true; d=720; cfg='x_shots=0;draw_distance=14;detail=45;drive_distance=30;textures=low;shadows=0;peds=10;traffic=10;w3d_bb=0' },
  @{ n='old3-view16';   b='b201-old-profile'; o=$true; d=720; cfg='x_shots=0;draw_distance=16;detail=45;drive_distance=30;textures=low;shadows=0;peds=10;traffic=10;w3d_bb=0' },
  @{ n='old3-view18b';  b='b201-old-profile'; o=$true; d=720; cfg='x_shots=0;draw_distance=18;detail=45;drive_distance=30;textures=low;shadows=0;peds=10;traffic=10;w3d_bb=0' },
  @{ n='old3-peds5';    b='b201-old-profile'; o=$true; d=720; cfg='x_shots=0;draw_distance=18;detail=45;drive_distance=30;textures=low;shadows=0;peds=5;traffic=5;w3d_bb=0' },
  @{ n='old3-texfull';  b='b201-old-profile'; o=$true; d=720; cfg='x_shots=0;draw_distance=18;detail=45;drive_distance=30;textures=full;shadows=0;peds=10;traffic=10;w3d_bb=0' },
  @{ n='old3-mip';      b='b201-old-profile'; o=$true; d=720; cfg='x_shots=0;draw_distance=18;detail=45;drive_distance=30;textures=low;shadows=0;peds=10;traffic=10;mipmaps=1;w3d_bb=0' }
)
'''
text = text[:start] + new + text[end:]
p.write_text(text, encoding='utf-8', newline='')
print('stage 5 plan written')
