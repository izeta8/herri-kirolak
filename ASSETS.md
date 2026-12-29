# Assets y licencias

| Asset | Origen | Licencia |
|---|---|---|
| `assets/fonts/Nunito-Variable.ttf` → `data/font.bin` | [Nunito](https://github.com/googlefonts/nunito) (Google Fonts) | SIL OFL 1.1 (`assets/fonts/OFL.txt`) |
| `data/logo.bin` (logo de la portada) | Propio, `tools/gen_logo.py`, con letras Nunito | Propio (Nunito: OFL 1.1) |
| `hbc/herri-kirolak/icon.png` (icono del Homebrew Channel) | Propio, `tools/gen_icon.py`, con letras Nunito | Propio (Nunito: OFL 1.1) |
| `data/sfx_*.bin` | Sintetizados por `tools/gen_sfx.py` | Propios (MIT) |
| Canción de la intro ("Ongi etorri lagun", Betagarri) y las de los menús | Las pone cada uno; `tools/make_music.py` y `make_menu_music.py` las preparan en `musica/` | **Con derechos: ni en el repositorio ni en las versiones que se reparten** |
| `assets/ui/hand_source.png` → `data/hand.bin` (mano del puntero) | Imagen que hizo y mandó el usuario; `tools/gen_hand.py` le quita la sombra y el "1" y la convierte | Del usuario (para este proyecto) |
| `data/tex_*.bin` (texturas de los escenarios) | Pintadas por código en `tools/gen_textures.py` | Propias (MIT) |
| Modelos 3D | Generados por código (`src/game`, `src/games`) | Propios (MIT) |
| Ropa vasca de los Miis (texturas) | Pintada por código en `tools/mii_outfit.py`; va en `hk_body.bin`, que no se sube (lleva también modelos de Resort) | Propios (MIT) |
