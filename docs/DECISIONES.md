# Decisiones del usuario

Registro de lo que el usuario ha decidido, con fecha y motivo. **No deshacer nada de esto sin preguntarle.**
Añadir una línea cada vez que decida algo (aunque sea pequeño).

## Producto
| Fecha | Decisión | Motivo / detalle |
|---|---|---|
| 2026-10-13 | Juego estilo **Wii Sports** con herri kirolak, para jugar con amigos en su Wii (Homebrew Channel) | No se publica; uso personal |
| 2026-10-13 | Repo **público** en GitHub | Que se vea en su perfil que hace side projects. Solo assets propios/CC0/OFL |
| 2026-10-13 | Textos del juego en **euskera**; el usuario habla en castellano | — |
| 2026-10-13 | Primer deporte: **Aizkolaritza**, como en la vida real (encima del tronco, V por delante, buelta, V por detrás) | Luego, uno a uno, el resto |
| 2026-10-13 | Personajes tipo Mii propios; **Miis reales más adelante** | — |
| 2026-10-13 | Sin música de momento (se añadirá) → desde el 29/12/2026, música en la intro y la portada | — |
| 2026-10-13 | **Menús con cruceta Y puntero IR**: de momento solo cruceta; el puntero se añadirá | El usuario quiere ambos, no "sin puntero" |
| 2026-10-13 | **Sin MotionPlus** | No tiene para 4 mandos |
| 2026-10-13 | **Lehiaketa siempre a la vez**: cada jugador con su mando, su aizkolari y su tronco en la plaza | No por turnos |
| 2026-10-13 | Cansancio **desactivado** | Se recuperaba tan rápido que no servía; rediseñar más adelante |
| 2026-10-13 | **Nada de textos que roten** (consejos cambiando abajo); sí la flecha grande "Orain: << EZKERRA / ESKUINA >>" | No le gustaban |
| 2026-10-13 | Darse la vuelta con **botón B** (no con gesto) | Descartó la opción de gesto |

## Control del hachazo
| Fecha | Decisión | Motivo / detalle |
|---|---|---|
| 2026-10-13 | Golpe = **subir el mando y bajarlo**; sin subir no hay golpe | Antes cualquier movimiento pequeño golpeaba |
| 2026-10-13 | El lado de la V lo da **la diagonal de la bajada**, no el giro de la muñeca | Más natural |
| 2026-10-13 | **Agarre oficial**: pulgar en 1-2, bajar en diagonal sin girar la muñeca | "Así es fácil de detectar" |
| 2026-10-13 | Indicadores: barra *Altuera* con "JO!" al estar arriba; aguja que se mueve durante la bajada; destello del lado detectado | Saber cuándo bajar |
| 2026-10-13 | La fuerza tiene que contar (medidor *Indarra*) y el golpe tiene que "pesar" (pausa, temblor, astillas) | — |

## Estilo gráfico y escenarios
| Fecha | Decisión | Motivo / detalle |
|---|---|---|
| 2026-10-13 | Descarta 4 estilos propios (pop, cómic, juguete de madera, cartel vasco) | "Lo que teníamos, mucho mejor" |
| 2026-10-13 | UI, menús y Miis con el estilo de **Wii Sports Resort**; **no** su ubicación ni su ambiente (nada de isla/playa) | Copiar el estilo gráfico, no el sitio |
| 2026-10-14 | **Cada deporte en un sitio real** que él dirá. Aizkolaritza = **probaleku de Usurbil** (zona empedrada entre Etxebeste e Irazu) | Que lo reconozca alguien de Usurbil |
| 2026-10-14 | Miis **calcados a los de la Wii** (cabeza de huevo, cara de línea, pelo de casco con picos, brazos) | Mandó capturas; mis versiones anteriores no le valían |
| 2026-10-14 | Tutorial de aizkolaritza **animado al estilo Wii Sports Resort** (el de tarjetas fijas era "muy cutre") | Quiere verlo en vídeo cuando no está en casa |
| 2026-10-14 | **Solo Miis de la consola**: cada jugador es uno de sus Miis del Canal Mii (se mantiene la opción de txapela) y el público también; nuestro editor queda solo de reserva | "Tengo bien de Miis en vez de crear tuyos propios" |
| 2026-10-14 | Miis **con las piezas oficiales** (opciones fijas de ojos, pelo, cara…) leídas de su propia Wii, y sus Miis del Canal Mii como jugadores | "Son opciones establecidas y fijas; tú te inventas las tuyas". Las piezas no van al repo |

## Palas
| Fecha | Decisión | Motivo / detalle |
|---|---|---|
| 2026-12-29 | Pala: **siguen siendo 3 niveles de CPU, reajustados**: Zaila casi nunca falla, Normala falla a veces y Erraza es mala | Del usuario, tras ver un cuarto nivel: "me quedaría con 3 como antes, pero ajustando la dificultad". Medido con `BOT_STATS`: pierden el 1 / 9 / 29 % de las bolas (antes 24 / 20 / 25 %). Los golpes seguros usan `inShot`; la ocasión la elige `sureContact` |
| 2026-12-29 | Pala, binaka: **Z del Nunchuk = "nirea!"**, pedir la pelota que le toca al compañero (CPU o persona). Matiza "el Nunchuk solo para moverse" (14/12) | Del usuario: "quiero jugar yo y está jugando el bot todo el rato"; en la vida real se dice quién le da. Lo decidió Claude: la persona tiene además 4 m de ventaja sobre su CPU (antes 1); no se puede pedir si el otro ya le está dando o quedan menos de 0,3 s; pedirla hasta 0,6 s antes del golpe del rival vale; el otro puede volver a pedirla |
| 2026-12-29 | Pala: **golpe normal y fuerte, la misma velocidad; el suave, lento** (para poder hacer dejadas lentas, que botan más cerca del frontis) | Del usuario, con poco cambio: "la última vez que jugamos era un juego jugable". Lo decidió Claude: solo cambia dónde empieza la escala (`WHIP_SOFT_G` 6 g); lo que ya iba a tope sigue igual |
| 2026-12-29 | Pala: **la grada se pisa**: el jugador sube corriendo, sin frenarse, a saltos de escalón en escalón, y la pelota bota en ella | Del usuario: "queda más épico". Lo decidió Claude: el segundo bote sigue acabando el tanto aunque sea en la grada; el público se aparta y anima al que sube; si la pelota da en el canto sin haber botado dentro, es fuera |
| 2026-12-29 | Pala: **la velocidad la pone la fuerza del mando; el tipo de golpe (arriba/abajo) solo dice si bota cerca o lejos**. Una dejada con todo sale igual de rápida que un largo | Del usuario: desde delante, en morado y fuerte, la dejada salía muy lenta; "así es mejor para hacer biparetas". Lo decidió Claude: un golpe flojo no lleva la velocidad acumulada |
| 2026-12-29 | Pala: **en morado la pelota siempre cae dentro**, también en el saque. Matiza "la mira manda, puede ser fuera" (23/12), que sigue para los demás colores | Del usuario. Lo decidió Claude: se corrige la mira lo mínimo, sin quitar fuerza |
| 2026-12-29 | Pala: **el peloteo se acelera con los golpes buenos y la velocidad se acumula**, lo dé quien lo dé, hasta que acaba el tanto. Sustituye al +3 % por cualquier golpe (que no se notaba) | Del usuario: "si dos jugadores buenos están jugando es fácil"; propuso el morado y dudaba del verde. Lo decidió Claude: morado +12 %, verde +6 % (más si se da fuerte), amarillo nada, rojo pierde la mitad, tope +80 %; la CPU suma según su nivel |
| 2026-12-29 | Pala (**a prueba**): se ven **las dos dianas desde que golpea el rival**, la segunda ocasión a media opacidad; se puede ir a la que se quiera. La diana **no se mueve nunca** una vez puesta. Sustituye a "si no se llega a la primera, la diana va a la siguiente" (23/12) | Del usuario: el círculo decía un sitio y luego se movía; y "así sabes dónde ponerte". Lo decidió Claude: la que pisas es la que manda, la cámara se abre para enseñar las dos y, si la pelota va a botar fuera, no sale diana |
| 2026-12-29 | Pala: la pala es **la paleta de la foto del usuario**: cabeza redonda con agujeros, cuello que se abre, mango con talón y sello verde. Sustituye a la hoja rectangular con cinta roja | Del usuario. Lo decidió Claude: el sello es un dibujo propio (la marca de la foto no, el repo es público) y la madera, algo más oscura para que se vea sobre el cemento |
| 2026-12-29 | Al ganar **suena una de sus canciones, al azar** | Del usuario. Las mismas de los menús; más alta (`PARTY_MUSIC_VOL`) y la fiesta dura 13 s para que llegue a la parte buena; sigue si se vuelve al menú |
| 2026-12-29 | **Pantalla de victoria** (todos los deportes, lehiaketa): los ganadores delante bailando cada uno a su estilo, los perdedores detrás y tristes, la grada saltando y bailando; y **más público** siempre | Del usuario. Lo decidió Claude: 8 bailes y 4 lamentos, el baile va con el Mii (siempre el mismo), caras de risa y de pena, 13 s (A los salta) y luego los resultados a la derecha sin tapar la fiesta; confeti; la grada se junta alrededor |
| 2026-12-29 | Pala: **más espacio entre la raya de fuera y la grada** (de 1,6 a 5 m, `SIDE_W`) | Del usuario: en la segunda ocasión el jugador se metía en la grada y no se veía el círculo. Lo decidió Claude: los 5 m (cabe la diana entera), que la cámara encuadre también las dianas de fuera de la raya y que ningún decorado tape la diana |
| 2026-12-23 | Pala: **dónde cae la pelota se tiene que ver bien desde el sofá, pero de manera sutil** | Del usuario. Lo decidió Claude: marca con una sombra que crece hasta llenarla justo al botar, camino a puntos solo si la pelota viene para una persona, y tamaño mínimo en píxeles para la pelota y las marcas. Después el usuario pidió la marca **la mitad de grande** (radio 0,25 m), con el mismo contraste |
| 2026-12-23 | Pala: **el gesto tiene que venir del lado de la pelota** (a la derecha del jugador, de derecha; a la izquierda, de revés). Sustituye a "derecha/revés automático" (15/10) | Del usuario: "el gesto que se tiene que hacer en la vida real". Lo decidió Claude: del lado contrario le da, pero mal (rojo) y se avisa; si el gesto no está claro, no penaliza; una flecha enseña el lado |
| 2026-12-23 | Pala: guía del suelo **grande y llamativa**, con zonas **rojo, amarillo, verde y morado (excelente)**, cada una más pequeña. Sustituye a "más sutil que llamativa" (20/12) | Del usuario: para saber con antelación el mejor momento |
| 2026-12-23 | Pala: tipo de golpe con las **flechas**: abajo = dejada, arriba = fuerte al fondo; la misma otra vez = normal (se queda puesto). **A solo para sacar, B nada**. Sustituye a B/A al golpear (16/10) y a "arriba/abajo no hacen nada" (20/12) | Del usuario: cambiar de las flechas a A y B "no es nada cómodo" |
| 2026-12-23 | Pala: **saque en largo (*luze*)**: con la A coge carrerilla y bota la pelota **detrás del 7, sin pisarlo**; tras el frontis tiene que botar **entre el 4 y el 7**. **Solo hay un saque**, y **dado en rojo no llega** (falta). ~1,7 s desde la A hasta el golpe | Del usuario |
| 2026-12-23 | Pala: **poco texto en pantalla**: tras el golpe solo sale "Bikain!"; el resto lo dicen los colores. Tipo de golpe con un dibujo; fuera la tarjeta "Nola jo", las barras del último golpe, el tanteo cantado y los tantos bajo el marcador | Del usuario: "3 cosas a la vez, demasiado… representar de otra manera que no sea texto" |
| 2026-12-23 | Pala: **cada uno con el color de su mando** (1 azul, 2 rojo, 3 verde, 4 amarillo: `WII_P_COLORS`), no el favorito del Mii, y **flecha siempre sobre la cabeza de todos**, en todos los modos | Del usuario: "yo soy el jugador 1 y tengo el color morado" |
| 2026-12-23 | Pala: en la pared, **solo las miras de quien tiene el turno** (1 contra 1, una; 2 contra 2, las dos del equipo). Sustituye a "las miras de todos" (20/12) | Del usuario |
| 2026-12-23 | Pala: la mira va **a saltos, una posición por toque** (7 en total) y **mantener la flecha no hace nada**. Sustituye al toque pequeño + mantener (20/12) | Del usuario: "no vamos a querer tanta precisión… spamear el botón" |
| 2026-12-23 | Pala: dar **claramente por el lado contrario** al de la pelota **no le da** (se puede repetir el golpe si aún hay tiempo); si es **dudoso, rojo**. En el saque no se mira el lado | Del usuario: "esto es lo que pasa en la vida real". Lo del saque y que un gesto muy flojo sea dudoso, decidido por Claude |
| 2026-12-23 | Pala: el golpe de una persona **nunca da en la chapa ni se va largo por darle fuerte** (`safeShot`), y el morado no se estropea por la fuerza… | Del usuario: "dar en el morado no puede ser perjudicial nunca" |
| 2026-12-23 | …**pero la mira manda**: la pelota sigue la trayectoria de lo que apuntas; si por ángulo sale por la derecha, es fuera **aunque el golpe sea morado** (también en el saque). Solo se corrige la mira cuando desde ahí la pelota no podría llegar al frontis | Del usuario, cambiando lo anterior (antes se metía dentro) |
| 2026-12-23 | …y el golpe **largo (flecha arriba), fuerte y en rojo se va fuera por el fondo ~1 de cada 3** (`RISK_*`). El rojo por gesto dudoso no cuenta: no es culpa del jugador | Propuesto por Claude, aprobado por el usuario |
| 2026-12-23 | **Nunca** aparece "Errekor berria!" en ningún juego. Los récords se siguen guardando y se ven en Errekorrak | Del usuario: "no me gusta" |
| 2026-12-23 | **Portada nueva**: cielo y plaza con cámara baja, logo dibujado (`tools/gen_logo.py`: letras con brillo, la O es un tronco, txapela), un aizkolari y dos pelotaris mirando a cámara, confeti al partir el tronco. Sin franjas, sin cinta de deportes y sin partido de fondo | El usuario la veía "muy cutre"; quería estilo Wii Sports. Diseño de Claude |
| 2026-12-23 | Icono del Homebrew Channel con el logo de la portada y un emblema (tronco con txapela, hacha y pala): `tools/gen_icon.py`. Sin Miis: va en el repo público | Del usuario: "ponle un icono más currado" |
| 2026-12-23 | Pala: con más de un jugador, el indicador dejada/normal/largo lleva el **borde del color** de su jugador | Cada persona tiene el suyo; con 3-4 no se distinguía de quién era |
| 2026-12-23 | Pala: si se pasa la primera ocasión y la pelota sigue siendo buena (vuelve de la **pared de atrás** o baja del mismo bote), sale **otra diana**; y si a la primera no se llega, la diana va directamente a la siguiente | Del usuario: "el golpe debería ser legal, pero no aparece el círculo" |
| 2026-12-23 | Pala: **solo se le da estando dentro de la diana**; fuera, imposible. En juego **cualquier color es golpe válido** (rojo incluido: peor, pero bueno) | Del usuario |
| 2026-12-23 | Menú HOME **con la estructura del de la Wii** (abajo "Wii Remote aukerak": vibración y **reconectar mandos** en orden con 1+2). Dibujado por nosotros: el oficial es de Nintendo (va en su kit de desarrollo) y no se puede incluir | Del usuario: quería el oficial |
| 2026-10-15 | Segundo deporte: **palas** (pala de madera en frontón). Primero el juego en un frontón provisional; el **frontón de Zarautz** después | El juego decide medidas y cámara; el sitio se viste luego |
| 2026-10-15 | **1v1 primero**, luego 2v2 | — |
| 2026-10-15 | Moverse con el **nunchuk**, **obligatorio** (sin él no se juega a palas) | Descartó el movimiento automático de Wii Sports y que se moviera solo sin nunchuk |
| 2026-10-15 | El golpe decide **momento y fuerza**; derecha/revés automático según la pelota (pronto = cruzada, tarde = a la pared; fuerte = rápida, suave = dejada) | Descartó que el lado del latigazo decidiera derecha/revés |
| 2026-10-15 | Saque: **A para botar + latigazo** | Como de verdad |
| 2026-10-15 | Partido a **10/15/22 tantos** a elegir | — |
| 2026-10-15 | Cámara **detrás, viendo el frontis** (algo alta), una sola pantalla | Sustituida el 16/10 |
| 2026-10-16 | **Juego de habilidad**: punto dulce (tiempo + sitio), apuntar con el stick, riesgo con la fuerza, volea y bote pronto, peloteo que se acelera, CPU por niveles (SPEC §6 v2) | "Ahora no es en absoluto un juego de habilidad" |
| 2026-10-16 | Cámara **isométrica y más cerca**, fija desde **atrás-derecha** (lado de la grada) | Descartó la lateral |
| 2026-10-16 | No probar en la Wii todavía: **iterar el diseño primero**, por pasos pequeños apuntados en el ROADMAP | Tiene pocos tokens |
| 2026-10-16 | ~~**Apuntar con Z + stick**~~ (sustituido el 14/12 por el puntero): el stick mueve; con Z mantenida el pelotari se planta y el stick mueve una mira en el frontis y la pared izquierda (biparetas). Fuerza = aceleración del golpe | Idea del usuario: "así es habilidad de la persona adónde tira" |
| 2026-10-16 | **Tipo de golpe con botones** al hacer el latigazo: B = dejada, sin botón = media cancha, A = tiro largo; la fuerza = aceleración | Del usuario |
| 2026-10-16 | Cámara **mucho más cerca** que sigue a la pelota: pelota cerca del frontis → cámara cerca; lejos → lejos | Del usuario |
| 2026-10-16 | La mira de Z solo marca la **dirección** (recorrido pared izquierda → txoko → frontis); la altura sale del tipo de golpe y la fuerza | Decidido por Claude al juntar botones y mira (revisar con el usuario) |
| 2026-10-16 | Iterar solo (sin el usuario) hasta un resultado excelente en juego, cámara, estilo y animaciones de Resort | El usuario deja el PC encendido toda la noche |
| 2026-10-16 | De momento **se queda la marca de bote**; sin valoración de calidad por puntos en entrenamiento | No los eligió |
| 2026-12-14 | Escenario de la pala: el **frontón de Urteta** (Zarautz) de las fotos del usuario, **totalmente estilo Wii Sports / Resort** (colores limpios y vivos, sin manchas ni pintadas; escudo simplificado). Medidas de juego sin cambiar | "Tiene que lucir este frontón de mi pueblo" |
| ~~2026-12-14~~ (sustituido el 20/12 por las flechas) | **Apuntar con el puntero IR**, y **Z fija / suelta la mira** (toque, no mantener). El Nunchuk **solo para moverse** (ya no se planta al apuntar). Sustituye a "Z + stick" | Del usuario: "el nunchuck solo sea para mover por la pista" |
| 2026-12-20 | Pala: **de 1 a 4 jugadores, banaka o binaka**, y la CPU rellena los huecos: 1 → contra la CPU o con una CPU contra dos; 2 → 1v1, o 2v2 contra CPU; 3 → 2v2 (el que va solo, con una CPU); 4 → 2v2 | Del usuario: "entre 1 y 4 personas, y entre parejas o individualmente" |
| 2026-12-20 | **Posizioak**: pantalla para elegir quién contra quién (cada uno mueve su Mii de equipo y delante/atrás; la CPU rellena) y **los tantos empiezan la partida** desde ahí. Sustituye a "elkarrekin / aurrez aurre" | Del usuario, con una captura del tenis de Wii Sports como referencia (diseño propio "familia Wii", no una copia) |
| 2026-12-20 | ~~Binaka con 2 jugadores se puede elegir~~ (sustituido por Posizioak) Binaka con 2 jugadores se puede elegir **elkarrekin** (juntos contra 2 CPU, lo que pidió) o **aurrez aurre** (cada uno con una CPU); con 3, los jugadores 1 y 2 juntos contra el 3 + CPU. Tanto, saque y turno por equipo (cualquiera de los dos puede dar); la CPU compañera solo va si está más cerca (el humano tiene preferencia) y si no se queda delante o atrás, al revés que él; al recuperar el saque, saca el otro de la pareja | Decidido por Claude. Revisar con el usuario en la Wii |
| 2026-12-20 | Los modos de cada deporte con **su propia explicación**, y **"Kolpe proba" en Aukerak** (no entre los modos de juego) | El usuario: al elegir pala salían botones "que no tienen nada que ver". Lo de moverlo a Aukerak lo decidió Claude |
| 2026-12-20 | Pala: la mira se mueve con las **flechas izquierda/derecha** del Wii Remote y **se queda donde se deja**; el Nunchuk sigue solo para moverse. **Arriba/abajo no hacen nada** de momento (A/B siguen eligiendo el tipo de golpe). Sustituye a "puntero + Z" | Del usuario: el puntero con el sensor "no me parece cómodo"; quiere colocar la pelota donde quiera |
| 2026-12-20 | Pala: la cámara mantiene **siempre a la vista, con margen, el punto donde se va a golpear** (se aleja y, si no basta, se desplaza hacia él) | Del usuario: en las pelotas largas el sitio donde ir quedaba fuera de cámara |
| 2026-12-20 | Pala: se ven **las miras de todos** (cada uno la suya, con su color), **también la de la CPU** | Del usuario |
| 2026-12-20 | Pala: **guía en el suelo**, "más sutil que llamativa": anillo donde ponerse y otro que se cierra en el momento de golpear | Del usuario: no era intuitivo dónde colocarse ni cuándo dar. La forma (anillos, color del jugador, destello) la eligió Claude |
| ~~2026-12-14~~ (sustituido el 20/12 por las flechas) | Con la mira fijada se ve un candado y un punto donde está el puntero; al empezar el latigazo la mira vuelve a donde estaba 0,15 s antes y no se mueve durante el golpe | Decidido por Claude (el puntero salta al golpear). Revisar en la Wii |

## Experiencia de uso
| Fecha | Decisión | Motivo / detalle |
|---|---|---|
| 2026-12-23 | **Sin menú "Jokalariak"**: al preparar la partida, los jugadores eligen Mii **uno por uno** en la lista completa de la consola, y no se puede repetir el que ya ha cogido otro | "Como se hace en otros juegos". Sustituye al editor de personajes; la txapela se pone y se quita ahí con + |
| 2026-12-23 | La forma de la txapela **se deja como está** | "Así está bien, no te compliques más con la chapela" |
| 2026-10-16 | Repaso de la experiencia de uso de todo el juego hecho por Claude a petición del usuario (sin tocar el gameplay): puntero IR, confirmaciones, mandos desconectados, pilas, Aukerak, indicador de pasos | "Mira qué mejorarías y mejóralo tú mismo" |
| 2026-12-14 | **Interfaz de diseño propio "familia Wii"** (cristal, formas redondas, animación con rebote, mano-cursor con el número del jugador, sonidos suaves). Pidió calcar la de Wii Sports Resort (GUI, cursor, menús): Claude no recrea el aspecto de un juego concreto, así que es un diseño original con ese espíritu | "Haz lo más parecido posible que sí tienes permitido" |
| 2026-12-14 | **Puntero: mano blanca recta** (índice vertical, contorno oscuro, número del jugador en la palma), **su propia imagen** (sin sombra ni el "1", que pinta el juego del color de cada jugador), a 58 px | "El puntero me parece muy feo… que la mano esté recta"; luego "es gigante… pon esta misma imagen" |
| 2026-12-14 | Logo del título **sin "Wii"**: HERRI KIROLAK con letras que caen y rebotan (rojo/verde ikurriña), txapela sobre la H y cinta con los deportes (`GAME_SUBTITLE`) | Parte del rediseño propio |
| 2026-10-16 | El tutorial "Nola jokatu" sale solo **la primera vez** de cada deporte (se puede saltar con +) y siempre está en la pausa | Decidido por Claude: salía en cada entrenamiento. Revisar con el usuario |

## Desarrollo
| Fecha | Decisión | Motivo / detalle |
|---|---|---|
| 2026-12-23 | **Acabado de los escenarios: lo más parecido posible a Wii Sports / Wii Party, estilo Frutiger Aero** (cielo azul con resplandor, cristal que refleja, piedra clara y cálida, verdes vivos, sombras suaves). Texturas propias pintadas por código, nada de Nintendo | "Quiero que se sienta como si Nintendo hubiera sacado los juegos vascos". Los tonos concretos los eligió Claude |
| 2026-12-23 | Harness reforzado para subir la calidad visual y de uso: revisión con láminas antes/después, lista de calidad y medidor en la Wii | Del usuario: "que me mejores las partes que se pueden mejorar". Se sigue con C++/libogc/GX (recomendado por Claude) |
| 2026-10-13 | Sin lector de SD: instalar por **USB** (`ESD-USB`, F:) o por **WiFi** | El otro USB (`WiiGames`) tiene mal el conector |
| 2026-12-23 | Instalar el juego **por WiFi en la SD que ya tiene la Wii** (`install-wifi.ps1`), para abrirlo desde el Homebrew Channel sin el PC | Lo pidió el usuario; no hay USB conectado |
| 2026-10-13 | Probar con la Wii por WiFi (wiiload / actualización en caliente) y telemetría | Un solo monitor compartido con la Wii; el usuario escribe desde el móvil |
| 2026-10-13 | Construir un **harness** para crear juegos más rápido y con más calidad (docs, skills, herramientas) | Objetivo explícito del usuario |
| 2026-10-14 | Miis con las **piezas oficiales sacadas del disco de Wii Sports Resort** del usuario (solo en su USB y en Dolphin, nunca en el repo); si fallara, piezas propias a partir de sus Miis | El usuario quiere los Miis idénticos a Wii Sports |
| 2026-10-14 | **Cuerpos de Wii Sports Resort** (del disco del usuario, como las caras): **sin brazos**, manos de bola sueltas, torso en pera y piernas (jugadores) y torso de bala (público); camiseta del color favorito, pantalón y gerriko nuestros, sin logos | "Quiero que todos los modelos sean iguales"; con brazos "parecen Pinocho, no son así los de Resort" |
| 2026-10-15 | **Material de Resort** en los Miis (lightmaps, colores del TEV y **texturas de ropa** de Resort): la ropa ya no es nuestra, es la de los bolos (camisa hawaiana del color favorito, pantalón corto); se mantiene el gerriko. Ingeniería inversa del disco y de las decompilaciones públicas, nunca código de Nintendo en el repo | "Has conseguido la cara parecida, pero los cuerpos en absoluto"; pidió el material de Resort explícitamente |
| 2026-10-15 | Jugadores **con piernas** (A6/B6) y público **sin piernas** (C1), las dos categorías de Wii Sports | "Te has acercado mucho"; confirmado al ver la galería |
| 2026-10-15 | Jugadores con **ropa tradicional vasca** en vez de la tropical de Resort (hombre: chaqueta azul marino, camisa blanca, pañuelo, gerriko rojo, pantalón a rayas, abarkas; mujer: chal con flecos, delantal blanco, falda/medias negras, alpargatas). El público, colores lisos. El color del jugador va en el pañuelo y en el dibujo del chal; el gerriko va pintado bajo la chaqueta (como en la foto), sin el gerriko 3D | Mandó fotos de los dos trajes: "son clavados a Wii Sports" |
| 2026-10-15 | **Sin proporciones por altura/complexión**, como Resort (su ejecutable no lee esos campos) | Pidió la selección por altura y complexión; el análisis mostró que Resort no la hace |
| 2026-12-29 | **Intro con "Ongi etorri lagun" (Betagarri)**: cada parte de guitarra (2 compases) es un cambio de cámara y en el "drop" entra la portada con todos; se salta con A | Idea del usuario, que baja la canción. Tiene derechos: solo en `build-wii`, nunca en el repo ni en la versión pública (sin ella, la portada de siempre). Solo sale al arrancar |
| 2026-12-29 | **Música en los menús: 15 canciones elegidas por el usuario** (eran 17; quitó «Euskal rock & roll» y «Porru patata»), en orden aleatorio y sin música en las partidas. Cada una empieza **8 s antes de su momento "ostia, qué guapo"** (primer verso, estribillo o subidón), no desde el principio | "algunas tienen intros que no son reconocibles". Los puntos los ajusta él en `musica/ajustar.html`. Van en la SD de la Wii, no en el repo |

## Online (diseño en `docs/ONLINE.md`)
| Fecha | Decisión | Motivo / detalle |
|---|---|---|
| 2027-01-02 | Online en tiempo real, empezando por **pala**, entre Wii y Dolphin | Jugar con un colega a distancia |
| 2027-01-02 | **Salas con código y también matchmaking** con desconocidos; Elo más adelante | — |
| 2027-01-02 | **Cualquier reparto de personas entre consolas** (1+1, 2+2, 3+1…) | En el 3+1 hay compañeros en casas distintas |
| 2027-01-02 | Servidor en el **home lab del caserío** (LXC de Proxmox, Ubuntu Server), **sin abrir puertos** | Ya expone sus servicios con cloudflared. "Por ahora" |
| 2027-01-02 | Si alguien se cae: **esperar unos segundos y luego CPU** | — |
| 2027-01-02 | **Todas las pantallas tienen que ver lo mismo** (dentro o fuera, izquierda o derecha), con la menor latencia posible | "Debe ser riguroso". Manda sobre la fluidez: si falta una consola, se para para todos |
