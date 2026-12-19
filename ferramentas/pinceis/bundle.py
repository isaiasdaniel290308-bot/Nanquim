import zipfile, hashlib, os, datetime
from PIL import Image
out = 'Nanquim_Efeitos_de_Impacto.bundle'
files = [('brushes', f'brushes/{f}') for f in sorted(os.listdir('brushes'))] + \
        [('paintoppresets', f'paintoppresets/{f}') for f in sorted(os.listdir('paintoppresets'))]
md5 = lambda p: hashlib.md5(open(p, 'rb').read()).hexdigest()
man = ['<?xml version="1.0" encoding="UTF-8"?>',
       '<manifest:manifest xmlns:manifest="urn:oasis:names:tc:opendocument:xmlns:manifest:1.0" manifest:version="1.2">',
       ' <manifest:file-entry manifest:media-type="application/x-krita-resourcebundle" manifest:full-path="/"/>']
for t, p in files:
    if t == 'paintoppresets':
        man.append(f' <manifest:file-entry manifest:media-type="{t}" manifest:full-path="{p}" manifest:md5sum="{md5(p)}">\n  <manifest:tags>\n   <manifest:tag>Nanquim</manifest:tag>\n  </manifest:tags>\n </manifest:file-entry>')
    else:
        man.append(f' <manifest:file-entry manifest:media-type="{t}" manifest:full-path="{p}" manifest:md5sum="{md5(p)}"/>')
man.append('</manifest:manifest>')
now = datetime.datetime.utcnow().strftime('%Y-%m-%dT%H:%M:%S')
meta = f'''<?xml version="1.0" encoding="UTF-8"?>
<meta:meta>
 <meta:generator>Nanquim</meta:generator>
 <meta:bundle-version>1</meta:bundle-version>
 <dc:author>Nanquim</dc:author>
 <dc:title>Nanquim Efeitos de Impacto</dc:title>
 <dc:description>9 pincéis de efeito para quadrinhos: bolhas, gotas velozes, manchas de velocidade, estilhaços, pedras 3D, respingos, confete, fios e detritos. Bordas duras, sem desfoque.</dc:description>
 <meta:initial-creator>Nanquim</meta:initial-creator>
 <dc:creator>Nanquim</dc:creator>
 <meta:creation-date>{now}Z</meta:creation-date>
 <meta:dc-date>{now}</meta:dc-date>
 <meta:meta-userdefined meta:name="license" meta:value="CC0"/>
</meta:meta>
'''
with zipfile.ZipFile(out, 'w') as z:
    z.writestr(zipfile.ZipInfo('mimetype'), 'application/x-krita-resourcebundle', compress_type=zipfile.ZIP_STORED)
    for t, p in files: z.write(p, p, compress_type=zipfile.ZIP_DEFLATED)
    z.writestr('META-INF/manifest.xml', '\n'.join(man) + '\n', compress_type=zipfile.ZIP_DEFLATED)
    z.writestr('meta.xml', meta, compress_type=zipfile.ZIP_DEFLATED)
    z.write('preview.png', 'preview.png')
print(out, os.path.getsize(out))
