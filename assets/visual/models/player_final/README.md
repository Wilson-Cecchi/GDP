# Player industrial

O modelo editável está em [player_final.blend](player_final.blend). O export
ISPLYR04 preserva os 19 ossos e seis clipes da rig existente. O capacete
acompanha o pescoço e fica no grupo de corpo completo, junto ao trilho dorsal.
A câmera FPS desenha torso e pernas ao olhar para baixo, e usa as mangas e
braçadeiras novas com as luvas articuladas da arma.
Ao baixar a mira, o peito recua mais que o quadril para liberar a visão das
pernas. Agachado, as botas descem até o piso. O ajuste se aplica ao corpo
visível em primeira pessoa e usa a direção da cintura.

Os pontos de guarda ficam no trilho dorsal, na coxa direita para a pistola, na
coxa esquerda para a faca e na frente esquerda do cinto para a granada. Os
suportes integram a prévia. Os modelos dos itens guardados ainda dependem
da integração de inventário com esses pontos. O export atual usa projeção
para renderizar o desgaste laranja, enquanto os materiais do Blender usam UVs.

As quatro vistas de estúdio estão em
[`visual/validation/player_final_v1`](../../../../visual/validation/player_final_v1/).

O export tem 18.282 triângulos. O carregador e a captura OpenGL passaram nos
testes de pose, oclusão, FOV 60 e 100, POTATO e MEDIUM. O executável abriu a
Arena de Testes na GTX 1060 e renderizou 90 quadros com o novo modelo.

## Testar

A versão de distribuição carrega o Player de Blender e os materiais em
grafite por padrão. Na build de desenvolvimento, ative as opções de prévia
para testar o mesmo visual na Campanha ou no Modo Teste.

Na prévia, a lanterna fica na alça esquerda do peito. O suporte segue o osso
do peito e a cabeça articulada acompanha a mira. A lente permanece visível
com a luz desligada e é a origem do feixe quando ligada. Ao agachar, o peito
inclina a partir da cintura para manter a lanterna abaixo da linha dos olhos.
Com sombras ativas nas configurações, a lanterna projeta seu próprio mapa
de profundidade a partir da lente. O
[modelo editável](../player_flashlight/player_flashlight.blend) fica em um
arquivo próprio. Para exportar uma edição, abra esse arquivo e execute
`tools/blender/player_flashlight.py` no Blender.

```bash
cmake --build build/technical-ceiling-build --target gdp -j 4
GDP_PLAYER_FINAL_PREVIEW=1 GDP_STEALTH_MATERIAL_PREVIEW=1 __NV_PRIME_RENDER_OFFLOAD=1 \
  __GLX_VENDOR_LIBRARY_NAME=nvidia ./build/technical-ceiling-build/gdp --test-mode
```

## Exportar uma edição do Blender

```bash
blender -b -t 4 --python-exit-code 1 \
  assets/visual/models/player_final/player_final.blend \
  --python tools/blender/export_player_exosuit.py
python3 tools/blender/validate_player_exosuit_export.py \
  assets/visual/models/player_final/player_final.isplayer --self-test
```

Para gerar o ponto de partida a partir do exoesqueleto anterior, abra o
`player_exosuit.blend` em segundo plano e execute
`tools/blender/create_player_final.py`. O script protege o arquivo editável
quando ele já existe. Passe `-- --render` ao Blender para gerar as quatro
capturas de estúdio.
