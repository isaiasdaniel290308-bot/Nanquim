# Pincéis de efeito do Nanquim

Gera `Nanquim_Efeitos_de_Impacto.bundle` (9 pincéis: Bolhas, Gotas Velozes, Velocidade, Estilhacos,
Pedras, Respingos, Confete, Fios, Detritos). As formas são desenhadas em código, com bordas duras.

Ordem: `python3 gerar.py` (pontas .gih) → `python3 montar.py` (presets .kpp, precisa do preset
oficial `t)_Shapes_Spikes.kpp` do Krita 5 como modelo) → `python3 bundle.py` (pacote).

O pacote pronto fica em `nanquim-src/krita/data/bundles/` e é instalado junto com o app
(Android e Windows), pela lista de `CMakeLists.txt` dessa pasta.

Licença das formas e presets: CC0.
