# Armaduras — add-on para Archicad 30 (Windows), versão 0.1

Insere varões em 3D (Morph) em lajes e paredes seleccionadas, calcula o mapa de aço
e dá uma opinião de armadura segundo a NP EN 1992-1-1.

**Estado:** o cálculo foi testado; o código passou numa verificação de tipos contra o
DevKit 30. Ainda **não** foi compilado com Visual Studio nem testado no Archicad.

## Instalar directamente no PC
Extrair o zip para `C:\ArmadurasAddOn` e fazer duplo clique em `INSTALAR.bat`. Precisa de Internet e de permissão de administrador.

## Obter o instalador (pelo GitHub, sem instalar ferramentas)
1. Criar uma conta em github.com e um repositório novo (pode ser privado).
2. Com o GitHub Desktop, copiar para o repositório todo o conteúdo desta pasta, **incluindo a pasta oculta `.github`**, e enviar (Commit e Push).
3. No separador **Actions**, esperar que a execução "Build" termine.
4. Descarregar `Instalar-Armaduras-AC30`, extrair e executar o `.exe`.

O instalador pede permissão de administrador e copia o add-on para a pasta Add-Ons do Archicad 30.
O Windows pode avisar que o editor é desconhecido, porque o ficheiro não é assinado.

## Modo DEMO
O identificador (MDID) em `RFIX/AddOnFix.grc` é provisório (1/1), por isso o add-on só carrega
no **modo DEMO** (`Archicad.exe -DEMO`), que não grava projectos.
Para usar em projectos reais, registe-se em https://archicadapi.graphisoft.com, obtenha os
dois números, substitua-os e gere o instalador de novo.

## Usar
1. Seleccionar lajes **ou** paredes.
2. Menu **Tools** > "Inserir armaduras...".
3. Preencher os valores, ou carregar em "Sugerir (opiniao)", e depois "Inserir".
4. O resumo aparece no ecrã e é gravado em `mapa_aco.csv` na sua pasta de utilizador.

## Primeiro teste (num projecto de ensaio)
- Laje de 6 x 4 m, 15 cm, com um furo: ver em 3D e em corte se os varões estão **à cota certa**, dentro do betão.
- Parede de 4 m com porta e janela: confirmar o lado da parede (também com a parede invertida) e a interrupção nas aberturas.
- Repetir num piso diferente do 0.

## O que a opinião calcula
- Lajes: flexão numa direcção, simplesmente apoiada, vão menor; distribuição 20%; corte sem estribos.
  Cargas 1,35 G + 1,5 Q; betão a 25 kN/m3. Não calcula armadura superior, flecha, fendilhação
  nem consolas. **A "Malha superior" apenas repete a inferior.**
- Paredes: só armaduras mínimas.
- Não é um projecto de estruturas. Um engenheiro tem de confirmar antes de ir para obra.

## Limitações
- Sem emendas, amarrações, ganchos, estribos ou reforços junto a aberturas.
- Só paredes rectas e lajes sem arcos. Em elementos compostos, o recobrimento é medido da face
  exterior, incluindo os acabamentos.
- Aberturas feitas com a ferramenta Opening ou por operações de sólidos não são recortadas.
- Os varões não se actualizam se mudar a parede ou a laje: apague o Morph e insira de novo.
