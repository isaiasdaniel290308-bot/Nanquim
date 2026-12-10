# Modelos 3D Base para o Nanquim

Esta pasta reúne as malhas base anatômicas limpas (sem texturas/acessórios de personagens específicos, em material neutro *studio clay*) prontas para integração no motor 3D e referência de desenho/nanquim.

## Arquivos Disponíveis

| Arquivo | Descrição | Formato / Eixos / Escala |
| :--- | :--- | :--- |
| `Female_Base_Rigged.glb` | Corpo base feminino (proporções atenuadas, leve volume natural nas coxas, unhas humanas e pés planos apoiados em `Y = 0`) com esqueleto limpo (**359 ossos ativos**, erro de bind-pose `0.000m`) | glTF 2.0 Binário (`SkinnedMesh`), **Y-up**, frente **+Z**, **metros** |
| `Female_Base_Rigged.fbx` | Mesma base feminina com rig limpo em FBX 7400 | FBX 7400 Binário |
| `Male_Base_Rigged.glb` | Corpo base masculino (costuras do traje suavizadas, malha fechada) com rosto masculino esculpido, orelhas e olhos integrados sem costuras + esqueleto limpo (**186 ossos ativos**, cabeça vinculada ao osso `head`) | glTF 2.0 Binário (`SkinnedMesh`), **Y-up**, frente **+Z**, **metros** |
| `Male_Base_Rigged.fbx` | Mesma base masculina com rosto e rig limpo em FBX 7400 | FBX 7400 Binário |
| `Face_Bust_Study.glb` | Busto/rosto anatômico de alta definição (39.380 triângulos) centralizado na origem (`Y = 0` na base, altura `0,338 m`) para estudo facial e de iluminação | glTF 2.0 Binário, **Y-up**, frente **+Z**, **metros** |
| `Face_Bust_Study.obj` | Mesmo busto/rosto anatômico em formato Wavefront OBJ | OBJ (Y-up, metros) |
