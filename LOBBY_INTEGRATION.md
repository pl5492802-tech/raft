# Lobby visual asset — Raft 360

`assets/lobby_menu_online.png` is the approved lobby artwork with JOGAR, ONLINE, CONFIGURAÇÕES and SAIR DO JOGO.

## Integration status

The artwork is included in the project package, but it is **not yet rendered by the XEX**. The current `main.c` enters the 3D survival scene directly and the current renderer does not expose a PNG texture/sprite or text/UI drawing path. Simply adding this PNG does not make it appear in-game.

To finish the requested lobby faithfully, the next implementation needs an Xenos-compatible texture upload/draw path (or a supported fullscreen splash path), controller navigation, and actions for each menu item. The ONLINE option also needs a real multiplayer backend; the artwork alone is not multiplayer functionality.
