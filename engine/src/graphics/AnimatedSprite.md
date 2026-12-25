# AnimatedSprite

`AnimatedSprite` declara una hoja uniforme y sus animaciones. El objeto posee la
hoja, el reloj y el estado de reproducción; no posee una función de dibujo:

```cpp
AnimatedSprite coati{"assets/coati.png", {.frame = {16, 16}}};
coati.addAnimation(
  CoatiAnimation::Walk, {.frames = {0, 1, 2, 3}, .frameDuration = 180ms}
);
coati.play(CoatiAnimation::Walk, /*transition=*/120ms);
coati.update(dt);

Render::AnimatedSprite(
  coati, {x, feetY}, {.size = {80, 80}, .flipX = flip}
);
```

La posición de dibujo es el ancla; `anchor` vale `{0.5, 1}` por defecto. Un
tamaño cero usa el tamaño nativo de la celda. `Render::AnimatedSprite` no
actualiza el reloj.

Las animaciones pueden tener una duración por cuadro:

```cpp
coati.addAnimation(CoatiAnimation::Idle, {
  .frames = {0, 1},
  .frameDuration = 100ms,
  .frameDurations = {80ms, 160ms},
});
```

Los ids de animación son enums; el tipo y el valor forman la identidad. Las
células deben existir en la hoja. El margen y el espaciado se configuran en
`AnimatedSpriteOptions`. Las transiciones se muestrean como dos capas con
opacidades complementarias sin cambiar el reloj.

`SpriteSheetLayout` sigue disponible como geometría pura y se prueba sin GPU;
la clase antigua `SpriteAnimator` ya no existe.
