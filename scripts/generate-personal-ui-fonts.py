from pathlib import Path
import subprocess
r=Path(__file__).resolve().parents[1]; out=r/'lib/EpdFont/builtinFonts'
for name,size,weight in [('serif_ui_small',10,'Regular'),('serif_ui_subtitle',13,'Regular'),('serif_ui_subtitle_bold',13,'Bold'),('serif_ui_body',15,'Regular'),('serif_ui_body_bold',15,'Bold')]:
 with (out/(name+'.h')).open('w') as f:
  subprocess.run([str(r/'.venv/bin/python'),str(r/'lib/EpdFont/scripts/fontconvert.py'),name,str(size),str(out/'source/NotoSerif'/('NotoSerif-'+weight+'.ttf'))],stdout=f,stderr=subprocess.DEVNULL,check=True)
