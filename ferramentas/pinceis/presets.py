# Monta os .kpp a partir do preset oficial "t)_Shapes_Spikes" (ponta .gih aleatória)
import re, struct, zlib, io, sys
from PIL import Image, PngImagePlugin

def chunks(p):
    d = open(p, 'rb').read(); i = 8; out = {}
    while i < len(d):
        n = struct.unpack('>I', d[i:i+4])[0]; t = d[i+4:i+8]; body = d[i+8:i+8+n]; i += 12 + n
        if t == b'tEXt':
            k, v = body.split(b'\0', 1); out[k.decode()] = v.decode('utf-8', 'replace')
        if t == b'zTXt':
            k, rest = body.split(b'\0', 1); out[k.decode()] = zlib.decompress(rest[1:]).decode('utf-8', 'replace')
        if t == b'iTXt':
            k, rest = body.split(b'\0', 1); rest = rest[2:]; _, rest = rest.split(b'\0', 1); _, rest = rest.split(b'\0', 1)
            out[k.decode()] = rest.decode('utf-8', 'replace')
    return out

TPL = chunks('/tmp/kb/Krita_4_Default_Resources/paintoppresets/t)_Shapes_Spikes.kpp')['preset']

def setp(s, key, value, cdata=None):
    pat = re.compile(r'<param type="(string|internal)" name="' + re.escape(key) + r'">.*?</param>', re.S)
    m = pat.search(s)
    typ = m.group(1) if m else ('string' if cdata else 'internal')
    if cdata is None: cdata = (typ == 'string')
    body = f'<![CDATA[{value}]]>' if cdata else value
    el = f'<param type="{typ}" name="{key}">{body}</param>'
    return pat.sub(lambda _: el, s, 1) if m else s.replace('</Preset>', el + ' </Preset>')

def sensor(xml): return '<!DOCTYPE params> ' + xml + ' '

def make(name, gih, spacing, scale, colorMask, scatter, sizeMin, thumb, out, rot='livre', mirrorH=True, mirrorV=True, sizeSensor=None):
    s = TPL
    s = re.sub(r'<Preset paintopid="paintbrush" name="[^"]*">', f'<Preset paintopid="paintbrush" name="{name}">', s)
    s = setp(s, 'brush_definition', f'<Brush scale="{scale}" type="gbr_brush" useAutoSpacing="0" autoSpacingCoeff="1" '
             f'ColorAsMask="{1 if colorMask else 0}" brushApplication="{0 if colorMask else 1}" angle="0" spacing="{spacing}" BrushVersion="2" filename="{gih}"/> ', True)
    s = setp(s, 'requiredBrushFile', gih, True)
    s = setp(s, 'requiredBrushFilesList', gih, True)
    # opacidade cheia sempre (sem curva de pressão): nada de traço apagado
    s = setp(s, 'OpacityUseCurve', 'false'); s = setp(s, 'OpacityValue', '1')
    s = setp(s, 'FlowUseCurve', 'false'); s = setp(s, 'FlowValue', '1')
    # tamanho: pressão + sorteio (uns pequenos, alguns grandes)
    s = setp(s, 'PressureSize', 'true'); s = setp(s, 'SizeUseCurve', 'true'); s = setp(s, 'SizeValue', '1')
    s = setp(s, 'SizeSensor', sensor(sizeSensor or f'<params id="sensorslist"> <ChildSensor id="fuzzy"> <curve>0,{sizeMin};1,1;</curve> </ChildSensor> <ChildSensor id="pressure"> <curve>0,0.35;1,1;</curve> </ChildSensor> </params>'), True)
    # giro: livre (sorteado), segue o traço (ângulo do desenho) ou leve (pouco, luz coerente)
    s = setp(s, 'PressureRotation', 'true'); s = setp(s, 'RotationUseCurve', 'true')
    if rot == 'traco':
        s = setp(s, 'RotationValue', '1')
        s = setp(s, 'RotationSensor', sensor('<params id="drawingangle" fanCornersEnabled="0" fanCornersStep="30" angleOffset="0" lockedAngleMode="0"> <curve>0,0;1,1;</curve> </params>'), True)
    elif rot == 'nenhum':
        s = setp(s, 'PressureRotation', 'false')
    elif rot == 'leve':
        s = setp(s, 'RotationValue', '0.12')
        s = setp(s, 'RotationSensor', sensor('<params id="fuzzy"> <curve>0,0;1,1;</curve> </params>'), True)
    else:
        s = setp(s, 'RotationValue', '1')
        s = setp(s, 'RotationSensor', sensor('<params id="fuzzy"> <curve>0,0;1,1;</curve> </params>'), True)
    # espalhar nos dois eixos
    s = setp(s, 'PressureScatter', 'true' if scatter > 0 else 'false'); s = setp(s, 'ScatterUseCurve', 'true'); s = setp(s, 'ScatterValue', str(scatter))
    s = setp(s, 'Scattering/AxisX', 'true'); s = setp(s, 'Scattering/AxisY', 'true')
    s = setp(s, 'ScatterSensor', sensor('<params id="fuzzy"> <curve>0,0;1,1;</curve> </params>'), True)
    # espelhar ao acaso (mais variedade com as mesmas pontas)
    s = setp(s, 'PressureMirror', 'true' if (mirrorH or mirrorV) else 'false'); s = setp(s, 'MirrorUseCurve', 'true'); s = setp(s, 'MirrorValue', '1')
    s = setp(s, 'HorizontalMirrorEnabled', 'true' if mirrorH else 'false'); s = setp(s, 'VerticalMirrorEnabled', 'true' if mirrorV else 'false')
    s = setp(s, 'MirrorSensor', sensor('<params id="fuzzy"> <curve>0,0;1,1;</curve> </params>'), True)
    s = setp(s, 'PressureSpacing', 'false')
    s = setp(s, 'lodUserAllowed', 'true')
    s = setp(s, 'Texture/Pattern/Enabled', 'false')
    s = setp(s, 'MaskingBrush/Enabled', 'false')
    s = setp(s, 'EraserMode', 'false')
    img = Image.open(thumb).convert('RGBA').resize((200, 200), Image.LANCZOS)
    info = PngImagePlugin.PngInfo(); info.add_text('version', '2.2'); info.add_text('preset', s)
    img.save(out, format='PNG', pnginfo=info)

if __name__ == '__main__':
    import os; os.makedirs('paintoppresets', exist_ok=True)
