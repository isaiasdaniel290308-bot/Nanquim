# Testes rápidos do Nanquim

Rodam sem o Krita, só com o Qt 5, em cerca de 20 segundos:

```bash
testes/checar.sh
```

- `cena3d.cpp`: confere a geometria da Cena 3D. Desenha cada tipo de objeto e cada preset de vários ângulos com um z-buffer exato e falha se alguma face visível for descartada pelo motor (normal invertida ou peça aberta). No fim, roda o `paintScene` em todos os presets, na prévia e no rascunho.
- `estudio3d.cpp`: carrega os modelos de `assets/modelos-3d` com o leitor do app e confere o rig, todas as poses (vértices finitos, altura plausível) e os pés no chão em Neutro e Contrapposto.
- `stub/`: substitutos mínimos do `KConfigGroup` e do `KSharedConfig` do KDE, só para compilar sem o Krita.

O workflow **Checar código** roda o mesmo script a cada push que mexe em `nanquim-src/`, `testes/` ou nos modelos 3D.
