# Raft 360 — cena 3D inicial no Xbox 360 (XSDK)

Este pacote avança do teste de tela azul para uma **cena 3D renderizada pela GPU Xenos** usando o XSDK oficial. O código usa a API própria `xsdk/gpu.h`; não usa `Direct3DCreate9` nem tenta compilar como um jogo Direct3D de PC.

## O que já está implementado nesta etapa
- Renderização 3D em 720p com shaders GLSL compilados pelo XSDK para a GPU Xenos.
- Câmera em primeira pessoa: analógico esquerdo movimenta pela jangada e analógico direito controla a visão.
- Oceano procedural com ondas animadas no shader, variação de cor, brilhos especulares e padrões de luz na superfície.
- Jangada construída com tábuas individuais, vigas de sustentação, caixa e barril.
- Tubarão baseado no modelo OBJ fornecido, convertido em malha incorporada ao executável e animado atravessando a água.
- Teste de profundidade, buffers de vértices na memória da GPU, sincronização de apresentação e saída pelo botão Back.
- Mantidos os modelos OBJ e as texturas PNG originais para as próximas etapas.

## Controles
- Analógico esquerdo: andar pela jangada.
- Analógico direito: olhar para os lados e para cima/baixo.
- Start: abre o menu de pausa (Continuar, Configurações, Sair). Cima/Baixo escolhe, A confirma, B ou Start continuam.
- Back: abre/fecha o inventário (D-pad move o cursor; B, Back ou Start fecham).
- Configurações (tela com a arte de pergaminho): volume geral, música e efeitos sonoros (esquerda/direita), inverter eixo Y e X (A ou esquerda/direita), Voltar.
- A coleta, X gancho, Y comer, B beber.

## Compilação
O workflow `.github/workflows/build.yml` mantém o commit do XSDK que veio no `build.yml` enviado e gera o artefato `raft360.xex` no GitHub Actions. O XSDK gera `raft_shaders.h` a partir de `raft.vert` e `raft.frag` durante a compilação.

## O que ainda não é um jogo completo
Esta é a primeira cena jogável/visual, não o Raft completo. Ainda faltam inventário, coleta de destroços, crafting, fome/sede, construção livre da jangada, combate real com o tubarão, áudio, menus e salvamento. Os PNGs originais estão preservados, mas a cena atual usa materiais procedurais no shader; a ligação das texturas PNG e o carregamento dos outros modelos ficam para a próxima etapa.

**Importante:** o código foi conferido contra os exemplos e cabeçalhos do XSDK no commit fixado no workflow, mas não foi possível executar o toolchain XSDK nem testar em um Xbox 360 nesta sessão. O `.xex` precisa ser gerado pelo GitHub Actions e validado no console.


## Etapa 4 — Caixas, barris e madeiras no mar

Veja `ETAPA_4_DEBRIS.md`: os recursos agora são objetos 3D detalhados, flutuam e derivam ao redor da jangada, e podem ser coletados.


## Etapa 5 — mar compartilhado e balanço físico

A água visível no shader e a simulação no CPU agora usam a mesma função de onda e os mesmos gradientes. A jangada recebe deslocamento vertical e inclinação como um corpo rígido; a câmera acompanha a altura e o balanço, e caixas, barris, tábuas, galões e folhas amostram a superfície em suas próprias posições, com pequena oscilação adicional. O tubarão também é mantido abaixo da superfície animada.

A coleta e o inventário permanecem ligados ao sistema de gameplay. O código C dos módulos portáveis é compilado localmente com avisos tratados como erros. A integração final com a GPU do Xbox 360 ainda precisa de build no ambiente XSDK e teste no console.

## Etapa 7 — chuva e relâmpagos
Veja `ETAPA_7_CHUVA_RELAMPAGOS_AUDIO.md`. A cena inclui chuva procedural visível, clarões de relâmpago e um recurso WAV de trovão. A reprodução do WAV ainda depende da integração de uma API de áudio XSDK, que não está conectada ao loop do jogo.

## Etapa 8 — áudio e raio
Veja `ETAPA_8_AUDIO_RAIO.md`. O WAV foi embutido no binário e o módulo XAudio2 dispara o trovão no início de clarões fortes; raios ramificados são desenhados proceduralmente no céu. A compilação XEX e o teste de áudio ainda precisam ser confirmados no toolchain/console alvo.

## Lobby artwork

O lobby aprovado (JOGAR, ONLINE, CONFIGURAÇÕES, SAIR DO JOGO) agora é a tela inicial do jogo. Veja `LOBBY_INTEGRATION.md`.

## Menu/controller work (partial)
See `MENU_CONTROL_STEP.md`. D-pad/A/B menu state handling was added; Back no longer exits. The approved lobby art is still an asset only: rendering it with labels needs a texture/bitmap-font UI path. Online remains a placeholder pending the user's multiplayer provider details. Settings toggles are not yet wired to live game configuration.


## Etapa 9 — gancho com corda e coleta física
- X lança um gancho com velocidade inicial e gravidade; a corda fica visível entre a mão/câmera e o gancho.
- O gancho recolhe um destroço quando o atinge e atualiza o inventário existente.
- O gancho retorna/desaparece ao tocar a água ou após o limite de voo.
- A e a coleta próxima continuam disponíveis.
- Testes portáveis de gameplay e ondas passaram. A compilação XEX e o teste no console continuam pendentes.


## Etapa 10 — braço e gancho em primeira pessoa

O gancho permanece visível na mão, com braço 3D, animação de arremesso e corda segmentada durante o voo. Ver `ETAPA_10_BRACO_GANCHO.md`. Testes portáveis de gameplay e ondas passaram; XEX/console ainda não verificados.


## Etapa 17 — salvamento do jogo
Veja `src3d/savegame.c` (formato com CRC32, portável e testado) e `src3d/savefile_xbox.c` (gravação em arquivo no console). Salva automaticamente ao abrir a pausa (Start), ao escolher Sair e a cada 60 s; mostra "Jogo salvo" no topo da tela. Em JOGAR > "Carregar jangada" o save é lido e aplicado (inventário, fome/sede/vida, destroços coletados, posição/olhar, clima e configurações). Save corrompido ou de jogador morto é recusado. O save fica na pasta `saves` ao lado do .xex (`game:\saves\raft360_save.dat`), criada automaticamente no primeiro salvamento (caminhos mudáveis com `-DRAFT_SAVE_PATH` e `-DRAFT_SAVE_DIR`). Testes portáveis passam; o build XEX e a gravação no console ainda não foram verificados.


## Etapa 18 — jangada de troncos
O convés agora é feito de 9 troncos redondos (10 lados, topo com anéis de madeira) amarrados por duas faixas de corda, inspirado na jangada "Rope-bound Log Raft" da Meshy. É uma recriação procedural em `add_log`/`add_rope_band` (main.c), não a malha original da Meshy. Para usar a malha exata, exporte o modelo em OBJ ou GLB e converta como foi feito com `models/shark_mesh.h`.
