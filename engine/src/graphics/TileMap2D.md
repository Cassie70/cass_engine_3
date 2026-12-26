# TileMap2D

`TileMap2D` es la capa de apariencia del mapa: posee su textura, catálogo de
tiles, estilos de nine-slice, capas y reloj. No posee ni deriva colliders. Los
ids de tiles y capas son enums; su tipo y valor forman la identidad.

```cpp
TileMap2D map{
  "assets/spritesheet.png", /*tileSize en mundo=*/32.0f,
  {.sourceCell = 16, .texture = {.filter = TextureFilter::Nearest}}
};
map.defineNineSlice(Ground, {16, 17, 18, 32, 33, 34, 48, 49, 50});
map.addLayer(Layer::World, {.z = -20.0f});
map.useLevel(level);
```

`tileSize` se mide en píxeles de mundo. `sourceCell` se mide en píxeles de la
textura y lo usan también las colocaciones rectangulares del nivel. Un
nine-slice debe declararse antes de usarlo: la API no supone que nueve celdas
contiguas formen el parche. Las esquinas conservan un tile de grosor; los
tramos centrales se estiran al rectángulo destino.

Los tiles estáticos, animaciones y nine-slices se declaran aquí porque son
apariencia. La colocación vive en `cass.engine.world.level2d`:

```cpp
import cass.engine.world.level2d;

Level2D<Tile, Layer> level;
level.addLayer(Layer::World);
level.useLayer(Layer::World);
level.addSolid(Ground, {-240, 168, 480, 96});
level.add(Flower, {x, y});

map.defineTile(Flower, 2);
map.defineAnimation(Foliage, {
  .frames = {0, 1, 2, 3}, .frameDuration = 140ms
});
map.useLevel(level);
```

`map.update(dt)` avanza el reloj de todos los tiles animados. `map.draw()` usa
la cámara del `Render::World` activo y ordena por z de capa, conservando el
orden de inserción a igual z.

`map.useLevel(level)` reemplaza los visuales del mapa usando las colocaciones
del nivel. Cada capa del nivel debe existir en el mapa con `addLayer`; las
colocaciones `Rect` necesitan un tile declarado como nine-slice. La física se
construye aparte y explícitamente con `physics.addStaticBoxes(level.solids())`.
