import sys, os, glob; sys.argv=['x']
exec(open('presets.py').read())
for f in glob.glob('paintoppresets/*.kpp'): os.remove(f)
from PIL import Image
P = [
 # nome, gih, espaçamento, escala, cor-escolhida, espalhar, tamanho mínimo, giro, espelho H, espelho V
 ('Nanquim Bolhas',        'nanquim_bolhas.gih',        1.4, 0.5, False, 1.6, 0.25, 'livre', True,  True),
 ('Nanquim Gotas Velozes', 'nanquim_gotas_velozes.gih', 1.5, 0.5, False, 1.4, 0.30, 'traco', False, True),
 ('Nanquim Velocidade',    'nanquim_velocidade.gih',    1.6, 0.5, True,  1.8, 0.25, 'traco', False, True),
 ('Nanquim Estilhacos',    'nanquim_estilhacos.gih',    1.1, 0.5, False, 1.8, 0.20, 'livre', True,  True),
 ('Nanquim Pedras',        'nanquim_pedras.gih',        1.5, 0.5, False, 1.6, 0.30, 'nenhum', False, False),
 ('Nanquim Respingos',     'nanquim_respingos.gih',     1.0, 0.4, True,  2.2, 0.15, 'livre', True,  True),
 ('Nanquim Confete',       'nanquim_confete.gih',       1.2, 0.3, True,  2.6, 0.20, 'livre', True,  True),
 ('Nanquim Fios',          'nanquim_fios.gih',          0.02, 0.6, True, 0.0, 0.90, 'traco', False, False),
 ('Nanquim Detritos',      'nanquim_detritos.gih',      1.3, 0.5, False, 2.0, 0.20, 'livre', True,  True),
]
thumbs = {'Bolhas':'bolhas','Gotas Velozes':'velozes','Velocidade':'pilulas','Estilhacos':'estilhacos','Pedras':'pedras','Respingos':'respingos','Confete':'confete','Fios':'respingos','Detritos':'respingos'}
for name, gih, sp, sc, cm, scat, smin, rot, mh, mv in P:
    t = thumbs[name.split(' ',1)[1]]
    Image.open(f'folha_{t}.png').crop((0,0,512,512)).save('/tmp/thumb.png')
    ss = None
    if name.endswith('Fios'):
        ss = '<params id="pressure"> <curve>0,0.25;1,1;</curve> </params>'
    make(name, gih, sp, sc, cm, scat, smin, '/tmp/thumb.png', f'paintoppresets/{name.replace(" ","_")}.kpp', rot, mh, mv, ss)
print(len(P), 'presets')
