# Auditoria da interface do Nanquim

Dezembro de 2026. Feita no código de `nanquim-src/libs/ui/` (40 arquivos, cerca de 33 mil linhas), comparando o que cada tela usa com o que `NanquimTheme.h` e `docs/CORES.md` definem. O objetivo é uma interface mais coesa e animações mais fluidas. Esta é a etapa 1. A etapa 2 é olhar as telas no tablet, e a etapa 3 é o protótipo do padrão unificado, aprovado antes de qualquer mudança no código.

Nota geral: **55 de 100**. A base é boa, mas cada tela foi escolhendo os próprios números.

## O que já funciona bem

- **Paleta com papéis claros:** 13 cores em `NanquimTheme::Palette`, com nome e função, e o `recolorStyle()`, que troca as cores-base das folhas de estilo pela cor de destaque escolhida pelo usuário.
- **Componentes básicos:** `nqButton`, `nqChip`, `nqLabel`, `nqDivider`, `chipRow`, `makeSheet` e `sheetHeader`.
- **Relevo em três níveis**, documentado em `CORES.md`.
- **Movimento com base sólida:** as transições usam uma foto leve da tela (`NanquimOverlay` e `lightShot`) em vez de animar os widgets de verdade. Há uma curva própria (`uiEaseOut`, cubic-bezier 0.23, 1, 0.32, 1), uma curva de gaveta e a opção de reduzir movimento.

## 1. Cores

- **Volume:** 533 cores em hex (61 diferentes) e 317 `QColor` escritos à mão fora do tema.
- **Dois sistemas em paralelo.** `Cor::` (em `NanquimUiBase.inc.h`) tem cores fixas, com 11 usos. `NanquimTheme::palette()` acompanha a cor de destaque. O que usa `Cor::AZUL` ou `Cor::CIANO` não muda quando o usuário troca a cor do app.
- **Destaque fixo em 36 lugares de 11 arquivos.** Em todos eles o verdete está escrito à mão em `QColor(...)`, e com outra cor de destaque esses pontos continuam verdes. Os que mais aparecem: tela inicial (7), galeria (6), Estúdio 3D (6), painel de pincéis (4), ajustes do pincel (3) e dock do polegar (3).
- **Texto sem token na paleta.** `CORES.md` define Texto (`#eeeae0`) e Texto suave (`#a8a398`), mas a `Palette` não tem cor de texto, e o código usa cerca de 14 tons: `#eeeae0` (81 usos), `#a8a398` (33), `#cfcabf` (15), `#7a766d` (11), `#f3eee3`, `#f4f1e8`, `#e3dfd5`, `#918c82`, `#6b675d`, `#b8b8b8`. O Estúdio 3D que fiz neste mês acrescentou mais quatro (`#d8d3c8`, `#9c968a`, `#f4f1ea`, `#7d786d`).
- **Cores de função fora da paleta:** os anéis de articulação usam vermelho, verde e azul próprios (`#e3705f`, `#86c66f`, `#5e9fe3`), que não são o Coral nem o Verde de `CORES.md`. Para eixos, a convenção de três cores faz sentido, mas elas devem entrar na paleta com nome.

**Proposta:**
- Pôr na `Palette` três tons de texto: Texto, Texto suave e Texto apagado (`#7a766d`, para dicas e rótulos desativados).
- Pôr também as cores de estado (Coral, Verde, Âmbar) e as três cores de eixo.
- Fazer o `Cor::` ler da paleta.
- Trocar os 36 destaques fixos por `palette().accent`, `accentLight` e `accentDark`.

## 2. Cantos

18 raios diferentes em CSS (3, 4, 5, 6, 7, 8, 10, 11, 12, 13, 14, 15, 16, 17, 18, 20, 22, 26) e mais 10 em `drawRoundedRect`.

**Proposta:** quatro raios, com cada um ligado a um tamanho de peça.
- **6:** etiquetas e miniaturas pequenas.
- **10:** botões e campos.
- **14:** cartões e painéis.
- **Pílula** (metade da altura): chips e barras flutuantes.

## 3. Alturas de toque

16 alturas mínimas diferentes, de 18 a 64 px. As mais comuns são 36 (18 usos) e 44 (20 usos). Há 44 estilos escritos direto no widget que mudam a altura ou a fonte de um `nqButton`: 22 no Cenário 3D e 13 no Estúdio 3D.

**Proposta:**
- **Três tamanhos de botão:** compacto 36 (só dentro de listas e grades densas), padrão 44 e principal 52.
- **Tamanho como parâmetro:** `nqButton` e `nqChip` passam a receber o tamanho, para nenhuma tela precisar escrever `min-height` à mão.
- **Mínimo de 36 px para qualquer alvo de toque.**

## 4. Tipografia

13 tamanhos em CSS (11 a 28 px), mais 10 em `setPixelSize`, e pesos 500, 600, 700 e 800 misturados.

**Proposta:** uma escala de cinco tamanhos e três pesos.
- **Tamanhos:**
  - 11: legenda
  - 12: rótulo pequeno
  - 14: corpo
  - 16: título de seção
  - 20: título de folha
  - Tamanhos maiores ficam só na tela de boas-vindas e na tela inicial.
- **Pesos:** 400, 600 e 700. O 800 sai.

## 5. Espaçamento

17 valores de `setSpacing` (0 a 24) e margens como 24/20, 26/22, 32/2 e 6/5.

**Proposta:** escala de 4, 8, 12, 16 e 24. As margens de folha ficam em 24/20 (a mais usada hoje).

## 6. Movimento

- **Durações:** 14 durações fixas (90, 95, 110, 125, 130, 135, 140, 145, 150, 160, 175, 180, 200, 220 ms), mais 320 e 260 na tela inicial e outras em variáveis. A diferença entre 125, 130 e 135 ms não se percebe; é número que foi sendo escolhido tela a tela.
- **Curvas:** `uiEaseOut` convive com `OutCubic` escrito direto (10 vezes), `OutQuint`, `OutBack`, `InOutCubic` e `Linear`.

**Proposta:**
- **Três durações:**
  - Rápida, 120 ms: menus, toques e avisos.
  - Toque, 85 ms: afundar e voltar de um botão (`MotionPress`).
  - Média, 260 ms: painéis, gavetas e trocas de página (aprovada no protótipo em 21/12; a lenta passou a 320 ms).
  - Lenta, 320 ms: telas inteiras.
- **Duas curvas:** `uiEaseOut` para entrar e uma curva de saída que acelera, para sair. A `softSpring` continua reservada para os raros feedbacks de conclusão.
- **Constantes em um lugar só**, no `NanquimUiBase`.

## 7. Fluidez

Pontos que podem engasgar, do mais provável para o menos provável:

1. **Entrada do modo Estúdio** (`NanquimStudio.inc.h`): três painéis reais com `QGraphicsOpacityEffect`, movidos com `move()` a cada quadro. O efeito redesenha o painel inteiro na CPU a cada quadro, por cima da tela OpenGL. O próprio código já evita isso no dock do polegar. **Troca:** usar a foto leve, como nas outras transições.
2. **Gaveta de Camadas** (`NanquimPanels.inc.h`): move o painel de verdade por 240 px em 200 ms, para poder ser interrompida. A lista de camadas é redesenhada a cada quadro. **Troca:** foto deslizando, com o painel real assumindo no fim; para continuar interrompível, a foto parte da posição atual.
3. **Menus, avisos e filmstrip:** também movem widgets reais (8 a 10 px em até 160 ms). São peças pequenas e o custo é baixo; só mexer se a medição apontar.
4. **`reducedMotionEnabled()`** lê a configuração a cada chamada (23 lugares, sempre no início de uma animação). É barato, mas pode virar um valor guardado que só é relido quando a opção muda.

**Antes de otimizar, medir** (regra do projeto). A proposta é um medidor de quadros ligado só nas Configurações para desenvolvedor, que registra quanto tempo cada animação levou e quantos quadros passaram de 16 ms. Com os números do tablet, a lista acima vira uma ordem real de prioridade.

## Ordem sugerida

1. **Feito:** **Tokens no tema:** texto, estados, eixos, raios, alturas, fontes, espaçamentos e movimento em `NanquimTheme` e `NanquimUiBase`, sem mudança visual.
2. **Feito:** **Medidor de quadros:** uma build só para medir.
3. **Cor de destaque (feito):** os 37 destaques fixos agora leem `NanquimTheme::palette()`; `Cor::AZUL` e `Cor::CIANO` saíram; o Estúdio 3D recebe a cor ao abrir; `testes/destaque.py` impede que um verdete escrito à mão volte.
4. **Protótipo do padrão unificado (aprovado em 21/12)** (cantos, alturas, fontes, espaçamento, durações) em algumas telas, para aprovação.
5. **Aplicação por área (feito em 31/12, branch `padrao-visual`):** todas as telas. Os 98 valores que sobravam fora da escala foram a 0, e `testes/escala.py` não deixa nenhum voltar (cantos, fontes, pesos, alturas e durações).
   - **Achados só vistos na tela:** o quadradinho escuro fora do canto redondo de toda janela, menu e painel; barras de rolagem de três jeitos, duas com setas; a faixa verde das camadas; setas de lista e de número por cima da borda; caixinhas do Krita marcadas sem o visto; miniaturas da galeria com faixas escuras; títulos cortados na Comunidade. No modo Clássico, "Ajustes do pincel" fechava os painéis fixos e a caixa de ferramentas; em "Sobre e créditos" os botões ficavam escondidos.
6. **Correções de fluidez** na ordem que o medidor mostrar.
