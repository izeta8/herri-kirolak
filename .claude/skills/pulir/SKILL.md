---
name: pulir
description: Mejora y revisa lo que se ve y se siente en Herri Kirolak (gráficos, luz, UI, menús, cámara, animación, UX) con láminas antes/después y la lista de calidad. Usar siempre que se toque algo visible, o cuando el usuario pida que quede más bonito, más Wii, más claro o más cómodo.
---

# Pulir

1. **Antes**: `scripts/review.ps1 -Scenes "N:20,…" -Name antes` con las escenas afectadas (lista en `docs/HARNESS.md`). Abrir
   cada `build/review/antes/NN-lamina.png`.
2. **Criticar** con `docs/CALIDAD.md`, punto por punto y con lo que se ve ("«Ondo!» tapa la cara del 2.º jugador"), no en
   general ("mejorable"). Elegir los **3 fallos que más se notan desde el sofá**; el resto, al ROADMAP.
3. Mirar `docs/DECISIONES.md`: lo que el usuario ya decidió no se cambia sin preguntar.
4. **Arreglar la causa**, un fallo cada vez. Si el arreglo es general (texto que no cabe, sombra), en `ui`/`gfx`/`font`, no en la
   pantalla suelta.
5. **Después**: **la misma lista `-Scenes`** (así las jugadas son idénticas), `-Name despues -Compare antes`. Abrir `NN-antes-despues.png` **y** la lámina completa
   (el arreglo puede romper otro momento). Si no se nota la mejora, deshacerla.
6. Repetir hasta que no quede ningún fallo claro, 3 vueltas como mucho. Después, enseñar al usuario el antes/después.
7. Comprobar `kvert` frente a la revisión anterior y, si ha subido, los `# perf` de la Wii al mandarla (skill `mandar-a-wii`).

Contar al usuario lo que ha mejorado, lo que sigue mal y lo que solo se puede juzgar en la tele.
