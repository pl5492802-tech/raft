# Menu/controller integration — partial

This step adds a controller-driven menu state machine to `main.c`:
- D-pad up/down selects the four main entries (Play, Online, Settings, Exit).
- A selects; B returns from subpages and opens the menu during gameplay.
- Back no longer exits the game; Exit is selected from the menu.
- Online is a placeholder and logs that the multiplayer provider must be integrated later.
- Settings currently has placeholder toggles for storm/audio; these are not yet connected to runtime settings.

Important limitations: this step does **not** yet draw the approved lobby image or readable menu labels. The existing renderer has no image/bitmap-font UI path. The current menu state is controller logic only, and the online option is not a network implementation. XEX compilation and Xbox testing have not been run here.
