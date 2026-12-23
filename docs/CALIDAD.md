# Calidad: cómo tiene que verse y sentirse

La referencia es Wii Sports Resort: formas simples, luz clara, **una** cosa importante en pantalla y respuesta inmediata a
cada gesto. Se revisa sobre las láminas de `scripts/review.ps1`, nunca de memoria. Método: skill `pulir`.

## Lista (mirar cada lámina y contestar)
**Se entiende en un segundo**
- ¿Dónde estoy yo, qué hago ahora y quién gana? Si hace falta leer para saberlo, falla.
- El jugador, el más visible: en juego, ≥ 90 px de alto (de 480); con 3-4 jugadores o cancha entera, ≥ 60.
- Nada tapa al jugador, a la pelota ni a la herramienta: ni carteles, ni decorado, ni el marcador. Mirarlo con la cámara en
  sus **extremos**, no solo en la posición cómoda.
- Un solo mensaje grande a la vez. Los avisos salen **encima** de la cabeza, no sobre el cuerpo.

**Texto y UI** (se lee a 3 m, en una tele de 480 líneas)
- Lo que hay que leer, ≥ 22 px; lo secundario, ≥ 18. Si no cabe, sobran palabras.
- Texto en una caja: con `font::fit` y margen ≥ 12 px. Probar la palabra más larga y nombres de 10 letras.
- Todo dentro de la zona segura: ≥ 28 px a los lados y ≥ 20 arriba y abajo.
- Lo elegido se distingue por color **y** tamaño. Los botones de una misma pantalla, alineados y con letra igual.
- Una pantalla = una decisión. Se llega a jugar en pocos pasos y B siempre vuelve.

**Imagen**
- Luz: caras y blancos con forma, sin zonas de blanco puro; sombras de color, no negras ni grises.
- El fondo, con menos contraste y saturación que los jugadores.
- Ninguna superficie grande lisa y vacía junto a otra llena de detalle.
- Lejos no parpadea nada: detalle de menos de ~2 px (rayas, rejas, juntas) fuera, o en textura con mipmaps.
- Todo lo que toca el suelo tiene sombra de contacto.

**Movimiento y tacto**
- Todo golpe: anticipación → impacto (pausa breve, sonido, vibración, partículas) → recuperación.
- Respuesta al gesto en el mismo fotograma en que se detecta. Nada aparece ni desaparece de golpe.
- El público y el sitio reaccionan a lo que pasa.
- La cámara no atraviesa ni se esconde detrás del decorado.

## Presupuesto de la Wii (60 fps = 16,7 ms, medido en la consola con `# perf`)
| Qué | Objetivo |
|---|---|
| cpu + gpu | < 14 ms de media y < 16,7 el peor |
| Vértices de `drawMesh` | orientativo: < 120 mil por fotograma; escenario < 60 mil. **Sin contrastar aún en la Wii**: ajustarlo con la primera medida |
| Texturas | en CMPR (4 bits por píxel) con mipmaps; 128×128 repetida para suelos y muros, 256×256 como mucho |
| Transparencias | pocas y pequeñas: cada capa a pantalla completa cuesta relleno |

La Wii hace bien, y casi no cuesta: texturas repetidas, dos o tres capas por superficie (TEV), oclusión pintada en el color de los
vértices, brillos tipo matcap (los Miis ya lo usan) y sombras proyectadas pequeñas. Le sienta mal: detalle hecho con
polígonos, transparencias grandes y muchas llamadas de dibujo distintas.

**Dónde gastar**: personaje > lo que manipula > suelo que pisa > público > fondo. Si algo no mejora la lámina, no se hace.

## Trampas de la IA (vistas en este proyecto)
- Revisar con una captura del mejor momento. La pala tenía columnas tapando la cancha y nadie lo vio.
- Subir la luz para que quede "alegre": quemó caras y ropa. Cambiar una luz cada vez y comparar antes/después.
- Añadir brillos, bordes y paneles para que "parezca Wii". Lo que da ese aspecto es el espacio, el tamaño y la claridad.
- Modelar cada piedra con polígonos.
- Decir "hecho" sin haber abierto la imagen.

## Texturas: el estilo de la casa
- Claras, cálidas y de poco contraste: el fondo no compite con los jugadores. Volumen suave (luz arriba a la izquierda), juntas blandas.
- Manchas grandes de ruido = suelo sucio. En cemento y paredes lisas, casi nada; la variación grande se da en el color de los vértices (`ground` en `world.cpp`).
- Cristales: `glass()` (azul claro arriba, oscuro abajo, destello en diagonal), nunca negro. Sombras: `World::drawShadow` a la altura del **suelo**.
- Revisar siempre las panorámicas (22, 23) y una escena de juego: de lejos se ve si la textura se repite demasiado.
