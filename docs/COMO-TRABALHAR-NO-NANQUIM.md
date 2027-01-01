# Como trabalhar no Nanquim (base estável 5.3.5)

Guia para qualquer pessoa ou IA que for mexer no código do Nanquim nesta arquitetura.

## Estrutura do repositório

- **`KRITA_REF`**: commit estável do Krita no servidor oficial (`https://invent.kde.org/graphics/krita.git`). Hoje: `1706bc8e0469b330017001fe9ddf89ddbfe15950` (Krita 5.3.5 final).
- **`nanquim-src/`**: arquivos 100% próprios do Nanquim (espelhando o caminho dentro do Krita).
  - C++: `libs/ui/NanquimTabletUi.cpp`, `NanquimTabletUi.h`, `NanquimSutImport.cpp`, `NanquimSutImport.h`, `NanquimWheel.h`, `libs/global/NanquimStepTimer.h`, além dos cabeçalhos das peças grandes (`NanquimScene3d.h`, `NanquimModel3d.h`, `NanquimTheme.h`, `NanquimSubView.h`, `NanquimSlider.h`, `NanquimActionRuler.h`, `NanquimWindowFit.h`, `NanquimPageLight.h`, `NanquimFileThumb.h`, `NanquimTextPanel.h`, `NanquimVideoInfo.h`, `NanquimTimelapseFile.h`).
  - **Cenário 3D em dez cabeçalhos** (`libs/ui/`):
    - `NanquimScene3dGeometry.h`: vetores, objeto, câmera, faces, peças e materiais.
    - `NanquimSceneParts.h`: `PartBuilder`, a caixa de ferramentas para montar objetos (caixa, torno, tubo, folhagem, figura chapada, acabamento).
    - `NanquimWallPainter.h`: pinta janelas fundas e relevos por cima da parede. `NanquimGroupPainter.h`: pinta os objetos feitos de peças (ordem entre elas, silhueta, tubos, folhas).
    - `NanquimCityBuildings.h` (16 tipos de prédio), `NanquimSceneVehicles.h` (10 veículos), `NanquimSceneStreet.h` (postes, árvores, piso de rua, viaduto e 25 peças de calçada e telhado), `NanquimSceneInterior.h` (paredes, escadas, colunas, blocos e 26 móveis).
    - `NanquimScenePresets.h`: as 20 cenas prontas, o quarteirão e as fichas do painel.
    - `NanquimScene3d.h`: a ordem de pintura da cena, sombras, fios, visor e cenas salvas.
  - **A interface de tablet fica dividida por área em arquivos `.inc.h`** (`NanquimGallery.inc.h`, `NanquimBrushes.inc.h`, `NanquimFocusMode.inc.h`, `NanquimStudio.inc.h`...). O `NanquimTabletUi.cpp` só os inclui, na ordem, dentro do namespace anônimo, e guarda `install()` e `applyLayout()`. Para mexer numa área, edite o `.inc.h` dela. Um `.inc.h` novo entra com uma linha `#include` no `.cpp`, no ponto em que as declarações de que ele depende já existem, sem mexer em `patches/` nem no CMake. O mapa de funções por arquivo está em `docs/MAPA-codigo-nanquim.txt`.
  - Android/Java e recursos: `packaging/android/apk/...`, `krita/pics/nanquim/...`, `krita/data/themes/Nanquim.colors`, `krita/data/splash/...`.
  - **Edite esses arquivos diretamente em `nanquim-src/`** — sem gerar `.patch`!
- **`patches/`**: patches temáticos e disjuntos (nenhum arquivo do Krita aparece em dois patches):
  1. `0001-Nanquim-pacote-android-enxuto.patch` — remove plugins/dados de desktop no Android.
  2. `0002-Nanquim-desempenho-abertura-e-liquidificar.patch` — otimizações de abertura, memória, PNG e liquidificar multithread.
  3. `0003-Nanquim-ganchos-interface-tablet.patch` — ganchos no Krita para carregar a UI do Nanquim, tema, fontes, ícones e importação.
  4. `0004-Nanquim-identidade-e-abertura-android.patch` — nome, ícone, splash nativa, intents de importação e `versionCode` monotônico.
  5. `0008-Nanquim-pc-estavel.patch` — ícone dos Recentes sem abrir PSD/TIFF inteiro e salvamento automático que se espaça em páginas enormes e que continua ligado ao arquivo original quando é recuperado. (O 0005 a 0007 cuidam de salvar, pincéis de efeito e abertura com faixa. Patch novo que vale no PC precisa entrar também na lista de `windows.yml`.)
  6. `0009-Nanquim-fontes-na-hora.patch` — fonte adicionada com o app aberto aparece sem reiniciar.
  7. `0010-Nanquim-camada-cinza-rapida.patch` — camada em cinza numa página colorida é convertida por uma tabela de 256 tons, em vez de passar pixel a pixel pelo LittleCMS.
  8. `0011-Nanquim-medidor-do-traco.patch` — medidor do traço em português, com a conclusão escrita.
  9. `0013-Nanquim-ganchos-do-balao.patch` — três pontos virtuais no traço do Krita, para a ferramenta Balão juntar o traço com a camada do jeito dela. Não muda nada nas outras ferramentas.
  10. `0016-Nanquim-ganchos-da-camada-de-traco.patch` — por onde passam os traços, as formas, a grossura de cada ponto, a transformação da imagem inteira e o "Mesclar com a de baixo", para a camada de traço guardar as linhas.

## Como alterar arquivos próprios do Nanquim (`nanquim-src/`)

1. Atualize o ramo (`git pull --rebase`).
2. Edite o arquivo diretamente em `nanquim-src/` (ex.: `nanquim-src/libs/ui/NanquimTabletUi.cpp`).
3. Confira todas as APIs do Krita contra os cabeçalhos do commit em `KRITA_REF` (no 5.3.5, use `KoToolManager::instance()` — não existe `viewManager()->toolManager()`).
4. Rode `testes/checar.sh` (cerca de 1 min, precisa de `g++`, `qtbase5-dev` e `libqt5svg5-dev`). Ele compila os cabeçalhos que só dependem do Qt e roda os testes da Cena 3D (faces que somem, em todos os objetos e presets) e do Estúdio 3D (modelos, poses e pés no chão).
5. Mexeu na conversa com o Krita (`.inc.h` ou `.cpp`)? Rode também `testes/checar-krita.sh`. Ele confere a interface inteira contra os cabeçalhos de verdade do Krita, com os patches aplicados, e pega antes da build o erro de API que ela só mostraria depois de 40 minutos. A primeira vez baixa o Krita; as seguintes levam uns 15 segundos. Pacotes no Ubuntu: `libboost-dev libeigen3-dev liblcms2-dev libfreetype-dev libharfbuzz-dev libfontconfig1-dev libkf5config-dev libkf5i18n-dev libkf5coreaddons-dev libkf5widgetsaddons-dev libkf5guiaddons-dev libkf5itemviews-dev libkf5completion-dev libkf5itemmodels-dev libqt5opengl5-dev qtdeclarative5-dev qtbase5-dev libqt5svg5-dev`.
6. Faça commit normal no Git. Os workflows `Checar código` (os mesmos testes, cerca de 2 min) e `Verificar patches` (colisões e marcas de conflito) rodam sozinhos. Só depois vale rodar a build Android.

### Motor de vídeo e pré-visualização instantânea (PC)

- A opção de verdade da pré-visualização instantânea é `levelOfDetailEnabled`; use `KisConfig::setLevelOfDetailEnabled`. Ela só age com o zoom em 50% ou menos e com a página em "Alta qualidade" ou "Trilinear".
- `NanquimVideo.inc.h` deixa trocar o Direct3D (ANGLE) pelo OpenGL da placa. O `canvasState` do Krita não detecta queda: é gravado no `kritarc` e lido do `kritadisplayrc`. Quem protege é o `videoTrial` (pedido, abrindo, ok).

### Desempenho: o que já foi medido

- **Camada em cinza** ocupa metade da memória da colorida. Sem o patch 0010 ela custava cerca de 7 vezes mais para juntar com o resto da página; com ele, fica perto da colorida. O resultado é igual pixel a pixel.
- **Núcleos** (`NanquimCores.h` e `NanquimCores.inc.h`): Configurações > Desempenho > Núcleos do processador junta de novo um pedaço da página com todos, 3/4 e metade dos núcleos e fica com o mais rápido. Todos continuam sendo o padrão, a não ser que menos ganhe por mais de 6%.
- **Prévia do Cenário 3D** (`Scene3dViewport`): leve enquanto algo muda, completa em outra thread quando para. `previewKey` precisa conhecer tudo o que muda o desenho: opção nova na prévia entra lá, senão a tela fica com a imagem antiga. O que roda na outra thread não pode ler nada do widget. Teste em `testes/previa.cpp`.
- **O núcleo do Krita compila num Linux comum** (Ubuntu 24.04, Qt 5), sem o app: `cmake -G Ninja -DCMAKE_BUILD_TYPE=Release` e `ninja kritaimage kritalcmsengine`. Dá para medir e conferir um patch do motor em uns 30 minutos, antes de gastar uma build.
- **O aplicativo inteiro também abre num Linux comum**, com a interface do Nanquim: `ninja all`, `ninja install`, e na cópia de teste trocar por `#if 1` as linhas `#if defined(Q_OS_ANDROID) || defined(Q_OS_WIN)` de `KisMainWindow.cpp` e `KisApplication.cpp` (não vai para patch). Com `Xvfb` e `xdotool` dá para clicar e fotografar cada tela. Copiando arquivos para lá com `cp -a`, dê `touch` neles: a data antiga faz o `ninja` achar que nada mudou.

### Ferramenta Balão (`NanquimBalloon.cpp`, `NanquimBalloonShapes.h`, `NanquimBalloonBar.inc.h`)

- Um balão é um grupo "Balão N" com duas camadas de pintura, "Linha" e "Fundo". **Os nomes identificam o balão ao reabrir o arquivo**, por isso não são traduzidos: renomear uma das duas faz a próxima forma começar outro balão.
- A caneta usa o pincel atual num traço à parte (indireto). Ao soltar, `Stroke::mergePatch` junta tudo em pedaços de 256 px, em paralelo. A conta está em `meetMasks`: em "Juntar", a tinta nova some onde já havia miolo, e o miolo novo apaga a tinta velha. Por isso vale para qualquer pincel, sem vetor.
- O traço fecha sozinho quando a ponta volta a menos de 25% do tamanho dele (`shouldCloseLine`). Traço aberto (rabicho, manga, mecha) ganha o fundo, mas a boca fica sem linha.
- Criar as camadas e desenhar é um passo só no desfazer. `RefreshOnUndo` precisa ser o primeiro comando do grupo: no desfazer ele roda por último, limpa a tela e devolve a camada ativa.
- `QPainterPath::setFillRule` num caminho vazio já cria um ponto em (0, 0). Escolha a regra só no fim.
- **Os cabeçalhos do Windows põem `Ellipse`, `Polygon`, `Rectangle`, `Arc`... no espaço global.** Um nome nosso igual, usado com `using namespace`, só falha na build de Windows. O `checar-krita.sh` inclui `testes/stub/nomes_windows.h` para acusar isso antes.
- Duas ferramentas com a mesma prioridade na mesma seção trocam de lugar na caixa do Clássico a cada abertura.
- Barra contextual nova no modo Tablet: `newContextBar`, `contextBarButton`, `contextBarDivider` e `updateContextBar`, em `NanquimSelectionBar.inc.h`.

### Ferramenta Requadro (`NanquimFrameTool.cpp`, `NanquimFrameGeometry.h`, `NanquimFrameBar.inc.h`)

- Os quadros são formas vetoriais na camada "Requadros", a mesma dos arranjos prontos. A ferramenta lê a camada de novo a cada gesto (`Page`), então desfazer, a Faca do Krita e a edição de nós não a deixam desatualizada.
- A geometria trabalha com polígonos em pixels e só depende do Qt. Teste em `testes/requadros.cpp`.
- **Calha inteira:** `gutterEdges` junta todos os lados que formam a mesma calha. Puxar um lado anda com todos; puxar um canto gira todos em volta da outra ponta, e a largura não muda.
- **Tapar fora** é uma forma branca chamada "Calha", atrás das bordas, refeita a cada mudança. Esconde a arte das camadas de baixo sem apagar nada; o que deve sair do quadro fica numa camada acima de Requadros.
- `mouseMoveEvent` também chega durante o arrasto. O que ele muda (o destaque de quem está debaixo da caneta) precisa parar enquanto `mode()` é `PAINT_MODE`.
- `KoToolBase` já tem `cut()`, `copy()` e `paste()`: função nossa com esses nomes, chamada de dentro da ferramenta, precisa do namespace.

### Camada de traço (`NanquimLines.*`, `NanquimLineGeometry.h`, `NanquimLineTool.*`, `NanquimLineBar.inc.h`)

- É uma `KisPaintLayer` comum com a propriedade `nanquim-tracos`, um estado **imutável** com todas as linhas. Duplicar a camada leva as linhas; desfazer troca um ponteiro. Em outro Krita ela abre como camada de pintura.
- Cada linha guarda o caminho, o pincel (XML, uma vez só por pincel) e **a própria imagem** em quadradinhos de 64 px compactados. Apagar ou corrigir uma refaz só os quadradinhos dela, com as imagens das outras. Nada é pintado de novo sem precisar.
- `NanquimLine::newStroke` é a porta de entrada de todo traço. Numa camada comum devolve o traço de sempre.
- **Outra ferramenta mexeu na camada?** `synced()` compara a página com as linhas antes de cada mudança: o que sumiu vira borracha nas linhas, o que apareceu vira uma pintura por cima (`Patch`). Por isso nada se perde, mesmo com uma ferramenta que não conhece linhas.
- **Mudar de tamanho não borra**: `remade()` pinta a linha de novo com o caminho transformado. Como isso traria de volta o que a borracha comeu, a linha também é pintada no tamanho antigo, e a diferença para a imagem guardada vira máscara (`Bites`). `Line::seal` pula essa segunda pintura quando ninguém mexeu na linha.
- Na imagem inteira (`transformLayer`): quarto de volta e espelho só trocam os pontos de lugar; no resto as linhas são refeitas. Pincel que sorteia ou com textura de papel vai esticado, porque pintado de novo mudaria de cara.
- A ferramenta Transformar, numa camada de traço, abre "Corrigir linha › Escolher" com as linhas da seleção (ou todas) já escolhidas. Para moldar há o Empurrar; distorcer em perspectiva pede camada comum.
- **Empurrar** (o Liquidificar das linhas): `push()` move os pontos embaixo do pincel e cria outros onde a linha estica. A conta é feita na linha da tela a cada movimento da caneta; só pintar vai para o traço da imagem (`pushTo`). Se a tinta atrasa mais de 80 ms, os caminhos aparecem por cima até ela chegar. `m_planned` guarda onde cada linha vai parar, para uma passada rápida continuar da anterior antes de ela terminar de pintar.
- O que a borracha comeu também acompanha a linha entortada: `Reshape` guarda o caminho de antes e o novo, ponto a ponto, e `Counterpart` leva cada pontinho ao lugar que ele tinha.
- `attach()` troca a anotação no lugar, sem `addAnnotation`: ele daria a página como alterada só por abrir.
- `redrawn()` pinta uma linha com o pincel dela numa imagem escondida (`Workshop`). **Nunca chame na linha da tela.** O pincel precisa estar montado antes, na linha da tela, com `prepareBrush`: montar lê o banco de recursos, que não aceita outras linhas.
- **Não use `QtConcurrent::blockingMap` aqui.** No Qt 5, uma divisão dentro de outra trava quando faltam vagas (travou de verdade, com dois núcleos). O `parallel()` de `NanquimLines.cpp` nunca espera por vaga.
- Num cruzamento, o corte é no meio da outra linha. Numa quina (a outra acaba ali, `Crossing::corner`), vai até a borda de fora dela, senão o canto fica mordido.
- No arquivo: anotação `nanquim-tracos`, formato `NQT1`. `attach(image)` precisa rodar quando a página abre, senão as linhas não são lidas nem salvas.
- Testes: `testes/traco.cpp` (geometria, roda no `checar.sh`) e `testes/krita/linhas.sh` (motor de verdade, precisa da cópia local do Krita compilada; com `peso`, mede). No PC, com 2.000 linhas numa A4 de 600 pontos: 20 ms por traço, 30 ms por toque da borracha, 26 MB, 14 s para refazer a página toda em outro tamanho (em levas, dá para ver chegando), e de 0,2 a 0,7 s para pintar 50 a 110 linhas empurradas de uma vez.
- Ficam de fora os pincéis que misturam a tinta de baixo (`brushWorks`).

### Pressão da caneta (PC)

- Windows entrega a caneta por dois caminhos, WinTab e Windows Ink, e o app só ouve um. O Krita vem em WinTab e troca sozinho para o Ink se não houver WinTab instalado.
- **A escolha mora no `kritadisplayrc`, não no `kritarc`**: use `KisConfig::useWin8PointerInput()` e `setUseWin8PointerInput()`. Até 27/12/2026 o painel do Nanquim gravava no `kritarc` e a troca não fazia nada. O Krita oficial instalado no mesmo PC usa os mesmos arquivos: o que muda num muda no outro.
- O Prancheta manda a caneta pelo Windows Ink. Mesa Wacom costuma ir melhor em WinTab.

### Página pelo processador (PC)

- Configurações > Desempenho > Motor de vídeo > **Processador** grava `OpenGLRenderer=none` no `kritadisplayrc`: a página vai direto para a tela, como no Clip Studio. Medido em 27/12/2026 numa gravação do Prancheta: do levantar da caneta à tinta completa, 75 ms no Clip Studio e 163 ms no Nanquim pelo Direct3D; o tamanho da página não mudava nada.
- **Uma janela com um `QOpenGLWidget` ou `QQuickWidget`, mesmo escondido, passa inteira pela placa no Windows** (`SwitchableWidgetComposition` é falso no Qt 5). Neste modo o painel de propriedades do texto do Krita só nasce ao ser aberto (patch 0012). Painel novo com esses widgets precisa do mesmo cuidado.
- Zoom e giro reescalam a página inteira. O patch 0012 divide isso entre os núcleos e faz uma vez por quadro pintado. O resultado é igual pixel a pixel ao do Krita.
- Pré-visualização instantânea, qualidade da página e blocos de textura só existem com a placa; por isso somem das configurações neste modo.
- **A build de Windows abre no Wine**, sem placa de vídeo: `apt install wine64`, ambiente limpo (`env -i`, senão o Wine cai com `free(): invalid pointer`), `Xvfb` e `krita.exe --nosplash C:\\pagina.kra`. Dá para desenhar com `XTestFakeMotionEvent` a 240 pontos por segundo e medir de quanto em quanto tempo a tinta aparece. Mouse não é caneta: pressão e Windows Ink ainda precisam do PC de verdade.

### Mexer na memória (`patches/0014`, `NanquimFrameSleep.inc.h`)

- A imagem é feita de blocos de 64x64. Aberto na RAM, um bloco não tem compressão: 72 quadros de 1080p com quatro camadas são 27 MB no arquivo e 570 MiB na RAM.
- `KisTiledDataManager::hibernate()` guarda no arquivo de troca os blocos que ninguém está usando. Eles voltam sozinhos no próximo acesso, então nunca é preciso "acordar" nada. Só vale a pena para o que não entra na conta da imagem: reler um bloco custa uns 40 µs.
- `NanquimTileArena` devolve a memória ao sistema bloco a bloco. `SimpleCache` segura 1/64 da RAM para as pinceladas não irem ao sistema toda hora.
- `memoryPoolLimitPercent` fica em 0. Em 10 custava 441 MiB no teste e não acelerava o traço.
- Mudou algo aqui: compile o Krita e rode `testes/krita/estresse-blocos.cpp`. Um erro nesta parte estraga desenho.

### Mexer no time-lapse (`NanquimTimelapseFile.h`, `NanquimTimelapse.inc.h`, `NanquimTimelapseSheet.inc.h`)

- A gravação é um arquivo `.nqtl` por desenho. Cada passo guarda só os quadradinhos de 16 px que mudaram, num JPEG pequeno (2 a 3 KB por traço); de tempos em tempos entra um quadro inteiro, para pular direto para um ponto. Mudar o formato pede um número novo em `fileHeader()` e a leitura do antigo.
- Numa página de 6071 x 8598, um traço custa de 1 a 5 ms fora da interface. A página inteira só é lida no primeiro passo de cada sessão (uns 170 ms, também fora da interface).
- Quem lê a projeção é o `NanquimTimelapseCopyJob`, pelo agendador da imagem. Ler de outra thread fecha o app.
- `sigImageUpdated` marca o que mudou na tela, mas só `sigImageModified` faz gravar: sem isso, tocar uma animação entraria no vídeo.
- **Cópia automática recuperada** (`KisDocument.cpp`, patch 0008): cada cópia anota no grupo `NanquimAutoSave` do `kritarc` de que arquivo ela é. Aberta pelo aviso, na abertura do app ou direto da lista, ela salva no original (`nanquimSaveOverOrigin`, lido em `saveDocument`, patch 0003) e continua a mesma gravação. Se o original sumiu, não é `.kra` ou é mais novo, o app pergunta onde salvar, como antes.
- **Juntar versões** (`NanquimJoinVersions.inc.h`): para as cópias que já viraram outro arquivo. Grava por cima do original sem trocar o arquivo (no Android o endereço precisa continuar o mesmo), confere, emenda as gravações com `NanquimTimelapse::join()` e só então apaga a cópia.
- **De quem é a gravação:** o `.kra` leva o número dela na anotação `nanquim-timelapse`. `resolve()` cuida de arquivo renomeado, copiado, "Salvar como" e de outro aparelho. No desenho aberto a anotação guarda só o número; `NanquimTimelapseNote::clone()` põe a gravação inteira na cópia que o Krita faz para salvar, sem patch.
- Passando de 40 MB, `condense()` tira os passos desfeitos e depois um sim, um não. Ele não troca o arquivo com alguém lendo (`readers()`), porque o Windows não deixa.
- O quadro do vídeo é montado em `compose()`, igual na prévia e no arquivo salvo. No PC ele vai para o `ffmpeg` do pacote (no Windows, `libopenh264`); no Android, para o `NanquimTimelapse.java`.
- Teste: `testes/timelapse.cpp`.

### Mexer na câmera do Estúdio 3D (`NanquimModel3d.h`)

- Toda projeção passa pela struct `Lens`. O vertex shader repete a conta de `Lens::camToPixel`: mudou uma, muda a outra, senão as alças e as guias saem de cima do corpo.
- A lente vale para a **moldura da página**, sempre visível. `makeLens(aspecto)` é a câmera do papel; `viewLens()` é a mesma, encolhida para a moldura caber na tela.
- **Perspectiva** (`setPerspective`): a distância e a lente mudam juntas, então o que está na altura do alvo não muda de tamanho. Vai de 14 alturas do corpo até a lente encostar no vértice mais próximo. A pinça e a roda só mudam a lente (`zoomBy`): zoom não estraga a perspectiva.
- **Exagero** (`Lens::grow`): multiplica x e y por (alvo/profundidade)^k, no shader e em `camToPixel`. A grade desliga o exagero de propósito: a sala fica com a perspectiva certa.
- Distância de arrasto nunca é número fixo: use `Lens::metersPerPixel`, senão a alça corre na frente do dedo numa lente aberta. Eixos da câmera vêm de `Lens::right/up/ahead`, que já trazem a inclinação.
- `fitToPage` gira a câmera sem tirá-la do lugar. Mover a câmera para centralizar mudaria a perspectiva do enquadramento.
- Teste: `testes/estudio3d.cpp` confere tamanho constante, enquadramentos dentro da página, alça que segue o dedo e o estado que volta igual.

### Mexer na camada 3D da página (`NanquimModel3dLive.inc.h`)

- O modelo entra na página com a cara do estúdio (`captureModel`), em pedaços de 1024 px, só onde há corpo, com borda lisa (MSAA; sem ele, desenha o dobro e reduz). `writeModel3dPieces` grava só os blocos de 64 px com alguma coisa.
- A camada é comum e travada. O que a torna um modelo é o estado em JSON na anotação `nanquim-modelo-3d` do `.kra`, com o UUID da camada como chave: modelo, pose, câmera, luz, estilo, lugar na página e a camada da grade. Campo novo entra em `sceneToJson` **e** `sceneFromJson`.
- O `.glb` não vai no arquivo, só o nome. Sem ele no aparelho, a imagem continua e o app avisa.
- Trocar a imagem e o estado é um passo só do desfazer (`updateModel3dLayer`). O comando roda fora da linha principal: a anotação só é mexida na principal, por mensagem.
- A janelinha é uma `NanquimFloat` (abaixo) com o visor dentro: diálogo solto e troca de pai de `QOpenGLWidget` dão problema no Android. Fechar solta o modelo da memória.
- Nome que começa com "Modelo 3D" some na exportação junto com os rascunhos (`isDraftLayerName`), menos quando a camada tem retícula: aí é arte final e sai na página.
- O estilo Linha azul ainda usa `captureBlueDraft`: o alfa desse desenho guarda a distância, e `contours` tira dela o contorno.

### Mexer na retícula viva (`NanquimToneLive.inc.h`)

- A retícula é uma máscara de filtro do próprio Krita (`halftone`, com o gerador `screentone`) na camada: o cinza continua embaixo e o Krita recalcula os pontos sozinho quando se pinta ou apaga. Abre no Krita comum, menos o padrão Ruído, que usa o gerador nosso `nanquimgrain`.
- `applyTone` é o único lugar que escreve no filtro. Os ajustes da pessoa também vão no próprio filtro (`nanquim_reticula_*`), e `readTone` lê de volta: undo, cópia de camada e arquivo reaberto funcionam sem guardar nada à parte.
- Um tom só é uma camada pintada de cinza médio (`TONE_FLAT_GRAY`) e a densidade sai do brilho do filtro: cobertura = densidade quando brilho = 75 − 0,5 × densidade, com contraste 50. Preto puro fica preto e branco fica branco.
- A janelinha e o desfazer vêm da base `NanquimLayerFloat` (abaixo).

### Mexer nas camadas vivas: linhas, contorno, onomatopeia, extrair linha e rascunho azul

- **Base das janelinhas (`NanquimLayerFloat.inc.h`):** quem herda diz como ler da camada (`reload`), o que guardar antes (`begin`), como mostrar (`apply`) e qual comando desfaz (`finish`). A página acompanha o controle e, quando a pessoa para, entra **um** passo no desfazer, por `postExecutionUndoAdapter`. Não use `undoAdapter()->addCommand` para isso: ele espera a página inteira com a tela parada (segundos numa A4 em 600 DPI).
- Janelinha nova: uma classe com `static KisNodeSP find(KisNodeSP)` e uma linha `liveKind<Classe>(...)` em `buildLiveLayers`.
- **Linhas (`NanquimLinesLive.inc.h`):** camada geradora. O gerador embrulha o `screentone` do Krita, com o mesmo id, para o Krita comum não jogar a camada fora (lá ela aparece como retícula). Só os ajustes são guardados; `linePolygons` refaz as linhas, e cada bloco da página desenha só o pedaço dele (`clipLine`). A borracha apaga na seleção da própria camada, então mudar um ajuste não traz de volta o que foi apagado.
- **Contorno (`NanquimOutlineLive.inc.h`):** é o traçado do estilo de camada do Krita, o mesmo do Photoshop.
- **Onomatopeia (`NanquimSfx.inc.h`):** letras em vetor, num grupo cujo nome guarda os ajustes (`nq-sfx-` e um JSON). "Corrigir" troca o grupo e mantém lugar, giro e tamanho. O contorno é próprio (`growLetter`, só para fora): o do Qt deixava espinhos nas quinas.
- **Extrair linha (`NanquimExtractLive.inc.h`):** filtro nosso, `nanquimextrair`, numa máscara. A grossura acompanha o tamanho da página. Fora da página vale o pixel da beira, senão nasce um traço em volta.
- **Rascunho azul (`NanquimBlueDraft.inc.h`):** filtro nosso, `nanquimazul`, numa máscara. A exportação pula a camada (`isBlueDraft` em `renderPage`).
- Os filtros nossos somem no Krita comum; o desenho embaixo continua inteiro.

### Mexer nas janelinhas da página e nos ajustes lembrados (`NanquimFloat.inc.h`)

- `NanquimFloat` é a base das janelinhas por cima do desenho (modelo 3D e, por `NanquimLayerFloat`, as camadas vivas): título, recolher, fechar, arrastar e não sair da tela. Ao abrir, `settle()` a põe ao lado de outra que já esteja aberta.
- Tipo novo de camada que se mexe depois: um `LiveLayerKind` a mais em `buildLiveLayers`. O botão embaixo da página aparece sozinho quando a camada escolhida é daquele tipo, e a janelinha some e volta junto com a camada, até pelo desfazer.
- `remember(d, "janela.ajuste", controle)` faz a janela abrir com o último valor usado. Chame no fim, com as ligações prontas, logo antes de `d->open()`. Só grava ao aplicar; Cancelar não muda nada. Não use em opção que estraga a página se for esquecida ligada (esconder rascunhos, só preto e branco).

### Mexer nas juntas e nos dedos do Estúdio 3D (`NanquimModel3d.h`)

- São 51 juntas em `PoseJointId`: 21 do corpo e 30 dos dedos (`JFingerL`, `JFingerR`, polegar primeiro, da base para a ponta). A ordem vai para o arquivo das poses guardadas: junta nova entra **no fim**. Pose antiga, com 21, abre com os dedos como a mão pronta manda.
- Para saber de que lado ou de que dedo é uma junta, use `jointOnLeft`, `jointMirror`, `fingerOfJoint`, `phalanxOfJoint`. Somar `JSideOffset` só vale no corpo.
- O dedo soma duas coisas: a mão (`HandState`: punho, aberta, fechar) e o ajuste daquela falange (`pose.joint`). Por isso o limite depende da pose: use `jointRange(pose, ...)` e `clampJoint(pose, ...)`, não a tabela.
- `applyPose` gira o corpo, assenta as mãos e só depois gira os dedos (`applyJoints(..., JFingerL, JCount)`).
- Os eixos dos dedos saem da palma do próprio modelo (`palmFrame`), sem número fixo por modelo. 
- **Pele (`deformSkin`):** não é a média de matrizes comum, que murcha a junta. Mistura-se só o giro (quatérnio), e cada vértice gira em volta do miolo da carne (`turnCenter`, calculado ao abrir o modelo). Escala de cabeça e pernas entra antes, com o corpo parado.
- **Giro do braço e da perna:** o osso gira inteiro, e a carne torce aos poucos, vértice a vértice, pelo que está em `limbTwist` (quanto falta girar em cada ponta do membro). Não depende de o modelo ter ossos de torção. Um controle novo que gire um membro em volta dele mesmo tem de somar ali.
- `softenWeights` espalha os pesos bruscos do arquivo ao abrir, só no corpo (dedos, pés e cabeça ficam como vieram).
- **Modelo de fora:** para ter tudo isso, o `.glb` precisa dos nomes de osso do Unreal (`upperarm_l`, `index_01_l`...), de frente para +Z, em metros, pés no chão e braços a uns 45 graus. O que o usuário abre fica copiado em `meus-modelos-3d`, na pasta do app.
- Teste: `testes/estudio3d.cpp` gira as 30 juntas e confere que cada uma mexe só no próprio dedo e fecha para dentro da palma. Confere também o volume do corpo em 8 dobras e giros fortes. Ele aceita outra pasta de modelos no primeiro argumento.

### Mexer no cenário vivo da página (`NanquimScene3dLive.inc.h`)

- A cena entra sólida, em cinza, em cores ou só em linhas (`SceneLook`), numa camada travada embaixo do traço. A cena inteira fica na anotação `nanquim-cenario-3d` do .kra, pelo identificador da camada. Colocar na página é igual ao modelo 3D: `placeLayer3d`.
- `PageShot` junta tudo o que o desenho precisa e não lê nada do visor: opção nova que muda a página entra em `pageShot`, `toJson` e `fromJson`. `PageShot::render` pinta em faixas, uma por núcleo, e entrega cada uma assim que fica pronta (a página inteira de uma vez pesaria na memória).
- `paintScene3d` roda fora da linha principal e avisa no fim. A página pode ter sido fechada ou a camada apagada nesse meio tempo: por isso o aviso procura tudo de novo.
- Na página (`bare` em `paintScene`) não há céu, moldura, seleção nem texto. A grade e o horizonte vão numa camada de rascunho à parte.
- "Camadas separadas" e "Só guias" são camadas de rascunho comuns, sem cena guardada.
- Teste: a parte 4 de `testes/cena3d.cpp`.

### Mexer nos prédios do Cenário 3D (`NanquimCityBuildings.h`)

- Cada tipo é uma função da classe `CityBuilding` e uma linha em `citySpec()` (tamanho de fábrica, altura do andar, nome). Tipo novo entra **no fim** da lista, porque a cena salva guarda o número dele.
- Janela, porta e vitrine são `open(parede, ...)`; peitoril, coluna, cinta e placa são `rel(parede, ...)`. Os dois vivem presos à parede e são pintados logo depois dela, fora da ordenação geral. Volume que sai muito da parede (marquise, escada, sacada) é `boxOn`, uma peça de verdade.
- Faixa comprida vai por `band` ou `belt`, que a emendam nos mesmos cortes da parede (`cuts`). Chame `cuts` antes delas.
- Duas peças que se atravessam não têm ordem certa de pintura. Faça uma nascer na superfície da outra (veja `gableChimney`).
- Sorteio só por `rnd(chave)`: o prédio precisa sair igual toda vez que a cena abre. `look` é a variação que o usuário sorteia no painel.
- `testes/cena3d.cpp` confere os 16 tipos em 6 tamanhos e 6 alturas: janela fora da parede, janela em cima de janela, faixa sem emenda, número inválido e face que some.

### Criar ou mudar um objeto do Cenário 3D (veículo, móvel, peça de rua...)

- Um objeto é feito de grupos, e um grupo é feito de peças. A cena ordena os grupos como caixas; dentro do grupo, cada peça vem antes ou depois pela caixa dela.
- Abra um grupo novo (`group()`) para cada parte que pode ter alguém na frente e atrás ao mesmo tempo: assento e encosto, tampo e pés, pilar e viga.
- Peça sem reentrância fica como convexa (o padrão): a silhueta e a sombra dela saem do contorno convexo. Peça com reentrância leva `false` em `part()`, `loft()` ou `lathe()`; o teste acusa quem esquecer.
- `sortBox()` corrige a caixa de uma peça que atravessa outra (roda no para-lama, puxador na porta).
- Piso, parede e bloco grande usam `solo()`: cada face entra sozinha na ordem da cena, em pedaços. Friso comprido em parede sai cortado nas divisas (`strip()`), senão passa por cima dos móveis.
- Tipo novo de móvel, veículo ou peça: linha na tabela `...Spec` (nome e medidas de fábrica), função, `case` e a ficha em `NanquimScene3dSheet.inc.h`.
- Traço fino vai com `inkPen()` e `strokeLoop()`. O contorno com ponta redonda custa de cinco a oito vezes mais.

## Dependências do Krita (release `deps-kde`)

O servidor do KDE recusa as máquinas do GitHub (erro 403) desde 22/12/2026. As builds usam a nossa cópia dos scripts e dos pacotes de dependências, no release `deps-kde` do repositório (`scripts/clonar.sh deps`). Sem o release, elas ainda tentam o KDE por até 2 horas.

- **Quando refazer a cópia:** ao trocar o `KRITA_REF`. No Windows, rode `scripts/baixar-deps-kde.ps1` (a linha de uso está no começo dele), apague os arquivos antigos do release `deps-kde` e envie os novos.
- **Mexeu no programa ou no `clonar.sh`?** `python testes/deps_kde.py`, no Windows, ensaia tudo com um servidor de mentira.

## Como alterar um arquivo do Krita (`patches/`)

Só mexa em `patches/` se precisar de um gancho novo no código do Krita:

1. Monte a árvore do Krita no commit de `KRITA_REF`:
   ```bash
   git clone --filter=blob:none https://invent.kde.org/graphics/krita.git krita
   git -C krita checkout $(cat KRITA_REF)
   for p in $(ls patches/*.patch | LC_ALL=C sort -V); do git -C krita am --3way "$PWD/$p" || break; done
   ```
2. Faça a alteração mínima no arquivo do Krita e gere o patch com `git format-patch -1` (nunca à mão).
3. Teste a fila inteira do zero numa árvore limpa do `KRITA_REF` e verifique que `grep -rn '^<<<<<<<\|^>>>>>>>' patches/ nanquim-src/` volta vazio.

## Como atualizar para uma nova versão `5.3.x` do Krita

1. Rode o workflow **Verificar patches** passando a tag nova em `base_comparacao` (ex.: `v6.0.5.1` para Krita 5.3.5.1). Leva ~2 minutos e não compila.
2. Se os 4 patches aplicarem limpos e sem colisões em `nanquim-src/`, atualize `KRITA_REF` e rode uma build de teste.
3. Se algum patch falhar, ajuste apenas aquele patch específico em cima da nova base.

## Padrões visuais (cores, medidas e movimento)

- **Cores:** vêm de `NanquimTheme::palette()`. Lá estão as cores que seguem o destaque escolhido pelo usuário (`accent`, `accentLight`, `accentDark`...) e as fixas (`text`, `textMuted`, `textFaint`, `paper`, `danger`, `success`, `warning`, `axis[3]`). Não escreva verdete à mão em `QColor`, porque ele não acompanha a troca de cor do app. Em folha de estilo, passe o texto pelo `NanquimTheme::recolorStyle()`.
- **Medidas:** vêm de `NanquimTheme::Ui`: cantos (6, 10, 14 ou pílula), alturas de toque (36, 44 e 52), fontes (11, 12, 14, 16 e 20), pesos (400, 600 e 700) e espaçamentos (4, 8, 12, 16 e 24).
  - Uma peça mais redonda que 14 só passa como pílula: metade da altura, com `// pílula` na linha se a altura não estiver ali. Um painel dentro de outro de 14 com borda de 1 px usa 13.
- **Movimento:** `MotionPress` 85, `MotionFast` 120, `MotionMedium` 260 e `MotionSlow` 320, sempre com `uiEaseOut()`. Número escrito à mão em `setDuration` ou `runOverlay` reprova no `testes/escala.py`.
- **Cantos das janelas:** `makeSheet` já entrega o canto limpo. Janela nova fora dele usa `RoundWindow::on(janela)` antes de aparecer. Janela com visor OpenGL dentro usa `makeSheet(..., true)`, que recorta em vez de deixar transparente. Painel do Krita na moldura do Nanquim é recortado pelo `HostCornerCutter`. No Windows, só janela com `Qt::FramelessWindowHint` fica transparente; sem ele o canto sai preto.
- **Menus, dicas e barras de rolagem:** o `MessageStyler` põe o estilo único em cada um que nasce. Não escrever `QMenu` nem `QScrollBar` na folha de uma tela; se uma barra precisar de outra largura, o estilo vai nela mesma.
- **Desenhos dentro de uma folha de estilo:** `image: nq-visto`, `nq-ponto`, `nq-desce` e `nq-sobe` viram imagens na cor do tema (`NanquimTheme::markImage`).
- **Letra do app fora do Nanquim:** as barras e os painéis do Krita recebem a fonte pelo `KisUiFont::normalFont` (patch 0003), nos três sistemas. O nome na galeria é desenhado direto do arquivo da fonte (`QRawFont`), porque no Windows a busca pelo nome da família falha.
- **Fontes:** `NanquimTheme::bundledFont` procura a fonte nos lugares de cada sistema (dentro do app no Android, `fonts` ao lado do programa no Windows). Fonte nova: o arquivo em `fontes/`, a cópia no `windows.yml` e a licença.
- **Marcado:** o Qt ignora o `:checked` do pai num estilo como `QPushButton:checked QLabel`, e pinta todos. Nomes dentro de um cartão levam a marca `nqOn` (`cardLabels`).
- **Controles deslizantes:** nos dois modos, `SliderTouchFilter` leva o controle para onde a caneta tocou.
- **Movimento:** `Ui::MotionFast` (120 ms), `MotionMedium` (180 ms) e `MotionSlow` (260 ms), com `uiEaseOut()` para entrar e `uiEaseExit()` para sair. Prefira animar uma foto leve (`NanquimOverlay`, `runOverlay`, `lightShot`) a mover widgets de verdade, e respeite `reducedMotionEnabled()`.
- **Animação nova:** passe um nome para o `runOverlay`, ou chame `nqTrackAnimation(anim, "nome")` logo depois de criar a animação. Assim ela aparece no medidor de fluidez (Configurações › Desempenho › Medir fluidez das animações › Ver medições).
- **Contexto:** a auditoria completa e a ordem da migração das telas antigas estão em `docs/AUDITORIA-interface.md`.

## Regras de ouro (lições aprendidas)

- **Uma mudança arriscada por build:** misturar mudanças esconde a causa de bugs.
- **Teste novo junto com o recurso novo:** se der para medir sem o Krita (geometria, poses, cálculos), acrescente a checagem em `testes/` no mesmo commit.
- **Medir antes de otimizar:** validar no `KritaUsageLog.txt` e em gravação de tela antes e depois.
- **Só usar APIs confirmadas no `KRITA_REF`:** nunca usar método do Krita "de memória".
- **Mudança visual vai para protótipo antes do código.**
- **Armadilhas do Qt no Android:**
  - Nunca criar `QPixmap` global antes do `QGuiApplication` (use `static` dentro de função).
  - Evitar `QMessageBox` nativo; usar folhas do Nanquim (`makeSheet`, `nqConfirm`) ou `showToast`.
  - Sempre deixar `QScrollArea` transparente (`background: transparent; border: none;` e `viewport()->setAutoFillBackground(false)`).
  - Não depender de animações durante `openDocument` (bloqueia a thread principal).
