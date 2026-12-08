# Integração gráfica Raft 360

A primeira cena 3D XSDK está em `main.c`, com shaders em `raft.vert` e `raft.frag`. Ela usa diretamente `xsdk/gpu.h`, `xsdk/shader.h` e os exemplos oficiais do XSDK como referência.

- A malha do tubarão de `models/shark.obj` é convertida para `models/shark_mesh.h` e incorporada ao executável, evitando depender de caminhos de arquivos no Xbox.
- O oceano é uma malha estática com deslocamento animado no vertex shader.
- A jangada, os adereços e o horizonte são malhas procedurais construídas na inicialização.
- `camera.c` e `math3d.c` fornecem a câmera em primeira pessoa e a matriz de projeção com profundidade 0..1, como a GPU Xenos espera.
- Os módulos `water.c`, `lighting.c`, `shark_anim.c` e `obj_loader.c` continuam no projeto como base para próximas expansões; a cena inicial ainda usa água e iluminação diretamente no shader.

Os modelos OBJ e as texturas PNG originais continuam incluídos no pacote. A leitura de texturas PNG e o carregamento geral de OBJ ainda não foram conectados ao renderizador.


## Detritos flutuantes — Etapa 4

`make_pickups()` gera a geometria procedural das caixas, barris, tábuas, galão e folhas. A malha dinâmica é reconstruída a cada quadro para aplicar deriva e balanço, e enviada ao buffer `pickup_gpu`. O limite do buffer foi ampliado para 6.000 vértices; a cena atual usa 5.922 vértices no conjunto completo de recursos. Os pontos de coleta ficam logo fora do convés e dentro do alcance do jogador ao caminhar até a borda.


## Etapa 5 — campo de ondas único

`WaterSampleAt` é a fonte CPU da altura e das inclinações da água. A fórmula e as constantes são espelhadas em `raft.vert`, que deforma a superfície visível e posiciona o tubarão abaixo dela. `update_raft_wave` transforma apenas a geometria da jangada (não as ilhas/nuvens do horizonte) como um corpo rígido. `make_pickups` calcula a altura local de cada item e `apply_pickup_wave_pose` aplica inclinação e um balanço secundário leve. A câmera recebe altura, pitch e roll da mesma amostra no centro da jangada.
