# Rebuild the silent, indexed JPEG streams for the built-in movies.
from pathlib import Path
import struct,subprocess,tempfile
base=Path(__file__).resolve().parents[1]
(base/'gallery').mkdir(exist_ok=True)
for path in (base/'scenes').glob('*/assets/eco.mp4'):
 with tempfile.TemporaryDirectory() as folder:
  subprocess.run(['ffmpeg','-loglevel','error','-i',str(path),'-an','-vf','fps=20,scale=512:288:flags=lanczos','-q:v','5',folder+'/%05d.jpg'],check=True)
  frames=sorted(Path(folder).glob('*.jpg'))
  with open(base/'gallery'/(path.parents[1].name+'.fwj'),'wb') as out:
   out.write(struct.pack('<I',len(frames)))
   for f in frames:out.write(struct.pack('<I',f.stat().st_size))
   for f in frames:out.write(f.read_bytes())
