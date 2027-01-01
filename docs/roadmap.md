# Roteiro do Nanquim

| Item | Estado | Patch |
| --- | --- | --- |
| Build Android na nuvem, APK assinado | Feito | workflow |
| Tirar plugins pouco usados do Android | Feito | 0001 |
| Cronômetro da abertura no log | Feito | 0002 |
| Nome "Nanquim" no Android | Feito | 0003 |
| Abertura em ~15 s (sem o painel QML de texto) | Feito | 0004 |
| Abrir `.kpp` e `.bundle` pelo "Abrir com" | Feito (testado no Tab S10 Lite) | 0005, 0007 |
| Abertura animada nativa, ícone da gota, nome Nanquim | Feito | 0006, 0008, 0009 |
| Padrões leves no Android (filtro trilinear, prévia instantânea, 100 desfazer, teto de memória 35%) | Em teste | 0010, 0012 |
| Medir os ~10 s restantes da janela: KisViewManager ~4 s e ações das ferramentas ~6 s; agora detalhados | Em teste | 0011, 0012 |
| Interface nova, peça 1: barra do topo, trilho de painéis à direita, menu em "Mais" | Feito (testado no Tab S10 Lite) | 0011, 0013, 0014 |
| Abertura: ações repetidas das ferramentas (6,1 s → 1,9 s; abertura total ~10 s) | Feito | 0014 |
| Abertura: caixa de pincéis (KisPaintopBox, ~2,3 s) criada sob demanda | Próximo | — |
| Animações: saída da abertura, painéis deslizando, troca de tela | Feito | 0015 |
| Interface nova, peça 2 (design "Desenho"): barra do topo com título, ferramentas à esquerda, tamanho/opacidade verticais, recolher | Em teste | 0016 |
| Interface nova, peça 3 (design "Main"): galeria com novas páginas e recentes | Feito (testado no Tab S10 Lite) | 0018 |
| Requadros (arranjos prontos), balões de fala vetoriais, capítulos na galeria | Em teste | 0034 |
| Ferramenta Balão: contorno com a caneta, fundo automático, formas que se juntam, ficam na frente ou atrás | Em teste | 0013 |
| Requadros livres: cortar a página com um risco, quadro em polígono ou à mão, puxar cantos e calhas, tapar fora | Em teste | — |
| Time-lapse automático (quadro por traço, sem pausas) e exportação em MP4 | Em teste | 0026 |
| Inserir imagem como camada; remover desenhos da galeria | Em teste | 0025 |
| Pincéis do Nanquim: etiqueta com pincéis leves do motor nativo, aberta por padrão | Em teste | 0030 |
| Boas-vindas na primeira abertura e guia rápido | Em teste | 0030 |
| Interface nova, próximas peças: galeria inicial, ferramentas recolhíveis, boas-vindas | Próximo | — |
| Importador `.sut` (Clip Studio), v1: ponta pela miniatura, ajustes básicos | Em teste | 0032 |
| Liquidificar mais rápido: aplicação em várias threads | Em teste | 0019 |
| Liquidificar mais rápido: prévia leve enquanto arrasta | Planejado | — |
| Modo de interface "Clássico" (desktop), alternável no menu Nanquim | Em teste | 0033 |
| Ícones dos painéis no estilo do design; "Abrir com" por extensão; limites do time-lapse; cronômetros só com -DNANQUIM_TIMING | Em teste | 0033 |
| Chave de assinatura: fluxo que renova o cache a cada 3 dias (definitivo: segredos do repositório) | Feito | workflow |
| Design novo, etapa 7 · peça 1: paleta, fonte Satoshi, estados de toque, pairar da S Pen e foco | Em teste | 0051 |
| Design novo, etapa 7 · peça 2: dock do polegar (navegar, refazer, desfazer, cor), lado da barra, dedo sem pintar | Em teste | 0052 |
| Design novo, etapa 7 · peça 3: painéis sobrepostos com alfinete, popover de cor, ajustes do pincel fixados com prévia, faixas de largura | Em teste | 0053 |
| Design novo, etapa 7 · peça 4: roda de atalhos (camadas, matiz e triângulo de cor) no botão da S Pen e no toque longo da cor | Em teste | 0054 |
| Ícone Bico-gota (app, abertura, galeria) e marca NANQUIM em Chillax Bold | Em teste | 0055 |
| Lista de pincéis com a arte de cada pincel (como no Krita) e categorias por ícone | Em teste | 0056 |
| Cores rápidas (3 mais usadas) e salvamento mais rápido no Android | Em teste | 0056.5 |
| Build 60: painéis em pop-up preso ao botão, toque fora só fecha | Em teste | 0057 |
| Build 60: pairar da S Pen (ícone cresce, fundo e nome) | Em teste | 0058 |
| Build 60: modo foco com Pincel, Borracha e Lata de tinta | Em teste | 0059 |
| Build 60: ajustes do pincel e estabilizador em pop-up, com teste ao vivo | Em teste | 0060 |
| Build 60: roda de atalhos com pincéis (borracha, favoritos e recentes) | Em teste | 0061 |
| Build 60: tela inicial, redesenho 3 | Em teste | 0062 |
| Build 60.5: fluidez, pairar da S Pen refeito, tamanho no foco, cor fixada | Em teste | 0063 |
| Build 60.5: modo foco no formato do gesto de quatro dedos | Em teste | 0064 |
| Tela cheia do Krita com a cápsula vertical (o botão de foco usa a tela cheia nativa) | Em teste | 0065 |
| Caneta desenha ao fechar pop-ups; um toque fecha tudo; trava no "comer" do toque (não engola o desenho para sempre); âncora com nome estável; inserir imagem espera a camada de verdade | Novo (build 65) | 0066 |
| Jato no toque: triângulo da roda agrupado (laço por pixel só a ~33 Hz e repintando só a região), teto na memória de miniaturas, galeria não repete a animação de entrada | Novo (build 65) | 0067 |
| Recursos quebrados (presets de bundle que falham) saem da abertura — eram ~280 recargas por sessão; fotos das animações com DPR limitado (grab() de página passava de 50 MB) | Novo (build 65) | 0068 |
| Cronômetros de diagnóstico ligáveis no app (Configurações › Desempenho › "Registrar tempos no log") | Novo (build 65) | 0069 |
| Migração para Krita 5.3.5 estável (`nanquim-src/` + 4 patches), temas, Modo Foco, Camadas deslizantes e Central de Quadrinhos | Feito (`main`) | `nanquim-src/` |
| Prédios de Nova York no Cenário 3D: 16 tipos com janelas fundas e relevo, variação sorteada, quarteirão pronto | Feito (`predios-ny`) | `NanquimCityBuildings.h` |
| Peças novas em todas as cenas do Cenário 3D: 10 veículos, 25 peças de rua e telhado, 6 plantas, 26 móveis, paredes, escadas, viaduto e as 20 cenas recompostas | Feito (`cenas-3d`) | `NanquimScene*.h` |
| Time-lapse traço a traço: toca no app, 15 s, 30 s, 1 min ou tudo, seis formatos, marca, pula o que foi desfeito, salva também no PC e vai dentro do .kra | Em teste (`timelapse`) | `NanquimTimelapseFile.h`, `NanquimTimelapse.inc.h`, `NanquimTimelapseSheet.inc.h` |
| Salvamento automático recuperado continua no arquivo original, com o mesmo time-lapse; "Juntar versões" na galeria une as cópias que já estavam soltas | Em teste (`camada-de-traco`) | `patches/0008`, `NanquimJoinVersions.inc.h` |
| Memória: blocos livres voltam para o sistema, quadros distantes e camadas ocultas comprimidos no arquivo de troca, cor chapada dividindo bloco, sem reserva de cópias | Feito (`memoria`) | `patches/0014`, `NanquimTileArena.h`, `NanquimFrameSleep.inc.h` |
| Camada de traço: guarda cada linha; borracha até o cruzamento, traço inteiro ou normal; Corrigir linha puxa, empurra (molda várias de uma vez, sem borrar), engrossa, afina, suaviza, liga, move, gira, aumenta e troca cor e pincel; vai no .kra | Em teste (`camada-de-traco`) | `patches/0016`, `NanquimLines.cpp`, `NanquimLineTool.cpp`, `NanquimLineGeometry.h` |
| Retícula viva: os pontos acompanham o cinza que se pinta e apaga, com padrão, densidade, LPI, ângulo e cor numa janelinha; vale também para o modelo 3D da página. Retícula, linhas de velocidade, onomatopeia, contorno, extrair linha e exportar abrem com o último ajuste usado | Em teste (`reticula`) | `NanquimToneLive.inc.h`, `NanquimFloat.inc.h` |
| Estúdio 3D, modelo vivo na página: entra cinza como no estúdio, embaixo do traço, e muda de pose, câmera e lente numa janelinha enquanto se desenha; guardado no .kra. Câmera nova: perspectiva sem mudar o tamanho, exagero, inclinação e 8 ângulos prontos | Em teste (`camera`) | `NanquimModel3dLive.inc.h`, `NanquimModel3d.h` |
| Estúdio 3D, corpo que não quebra: junta que mantém o volume, giro do braço e da coxa espalhado no membro, pesos suavizados ao abrir e o cálculo repartido entre os núcleos | Em teste (`pele`) | `NanquimModel3d.h` |
| Estúdio 3D, dedo a dedo: 30 juntas novas (3 por dedo), mapa da mão com a câmera de perto, fechar um dedo só, giro do braço sem espremer e a lista Meus modelos | Em teste (`dedos`) | `NanquimModel3d.h`, `NanquimModel3dSheet.inc.h` |
| Olho de peixe no Estúdio 3D (pessoas): lente curva, grade de 5 pontos de fuga, 4 enquadramentos de perto, desenho da página por cima do modelo e rascunho no tamanho do papel | Feito (`olho-de-peixe`) | `NanquimModel3d.h` |
| Cenário 3D (Perspectiva), Sliders responsivos (toque direto + bolha), Referência flutuante (Sub View) e Régua de Ação (PENUP) | Feito (`main`) | `nanquim-src/` |
| Otimização máxima (rodada 1): hover 60 Hz com cache de ponteiros, TimeLapse sem polling de 500 ms, Pincéis sem `grab()` síncrono, coalescência de `LayoutRequest` e blit `RGB32` na Referência | Em teste (`otimizacao-maxima`) | `nanquim-src/` |
| Versão para Windows (usa o modo Clássico por padrão) | Ideia (por último) | — |

## Importador `.sut`

Um `.sut` é um banco SQLite. Plano: ler as tabelas da ferramenta (`Node`, `Variant`, `MaterialFile`), extrair a ponta (PNG) e a textura, e converter tamanho, espaçamento, pressão e opacidade para um preset `.kpp` do motor de pincel padrão do Krita. O traço fica parecido, não idêntico. Referência: os scripts de conversão da comunidade do Krita (Freya Lupen).

## Liquidificar

A ferramenta já existe no Krita (Transformar → Liquidificar). Plano:
1. Enquanto o dedo ou a caneta arrasta, deformar uma versão reduzida da camada (nível de detalhe), só na área do pincel.
2. Ao soltar, aplicar a deformação em resolução total, em várias threads.
3. Interface própria: barra inferior com Empurrar, Girar, Inflar, Encolher e Restaurar.

## Modos de interface: Tablet e Clássico

Duas interfaces sobre o mesmo motor, trocadas em Configurações → Interface (e por um botão no topo):

- **Tablet** (padrão no Android): barra fina, ferramentas recolhíveis, painéis que abrem só quando tocados.
- **Clássico** (padrão no Windows): menus no topo, barra de opções da ferramenta, caixa de ferramentas à esquerda, abas de documentos, coluna de pincéis rápidos ao lado da tela e painéis fixos à direita (cor, histórico, camadas).

Como fazer no código: o Krita já salva e troca arranjos de janela ("workspaces", arquivos `.kws`). O modo Clássico pode começar como um workspace do Nanquim mais um tema escuro com o azul-ciano. O modo Tablet é a interface nova. A troca salva a escolha e reabre a janela no modo escolhido.

Para Windows, o mesmo repositório pode ganhar um segundo workflow que compila o instalador `.exe`, com os mesmos patches.

## Formato `.sut`, estudado em 4 arquivos reais (2026-11-10)

- O arquivo é SQLite, com as tabelas `Node` (nome do pincel), `Variant` (cerca de 190 parâmetros) e `MaterialFile`.
- Parâmetros lidos sem problema: `BrushSize`, `Opacity`, `BrushFlow`, `BrushHardness`, `BrushInterval`, `BrushThickness`, `BrushRotation`, `AntiAlias`, `BrushUsePatternImage`, `TextureDensity`, entrada/saída do traço (`BrushUseIn/Out`), fita (`BrushRibbon`).
- As curvas de pressão ficam em blobs (`BrushSizeEffector`, `BrushFlowEffector`), ainda não decifrados.
- `MaterialFile.FileData` é um arquivo **tar**. Dentro: `thumbnail/thumbnail.png` (PNG comum, até 300 px, com a ponta ou a textura de papel) e `data/material_0.layer` (contêiner C2F paginado com a imagem em tamanho real; ainda não decifrado).
- Plano da v1: ponta a partir do `thumbnail.png`, parâmetros simples, pressão no tamanho por padrão. Limites conhecidos: ponta com no máximo 300 px, curvas de pressão e "fita" (ponta que acompanha o traço) não convertidas.
| Camadas vivas: linhas de velocidade, onomatopeia, contorno, extrair linha e rascunho azul entram num toque e continuam ajustáveis, com um passo só no desfazer e sem travar em página grande. Fonte do app também no Windows, marca de ligado, cartões legíveis | Em teste (`vivas`) | `NanquimLayerFloat.inc.h`, `NanquimLinesLive.inc.h`, `NanquimOutlineLive.inc.h`, `NanquimSfx.inc.h`, `NanquimExtractLive.inc.h`, `NanquimBlueDraft.inc.h` |
| Cenário 3D vivo na página: entra sólido em cinza (ou cores, ou linhas) embaixo do traço e muda de câmera, lente e blocos numa janelinha enquanto se desenha; desenhado fora da tela principal. "De baixo" não passa mais para baixo do chão | Em teste (`cenario`) | `NanquimScene3dLive.inc.h`, `NanquimScene3d.h` |
| Padrão visual em todas as telas: cantos, letras, pesos, alturas e tempos numa escala só; cantos limpos em janelas, menus e painéis; uma barra de rolagem só; fonte do app em tudo no Windows | Em teste (`padrao-visual`) | `NanquimTheme.h`, `testes/escala.py` |
