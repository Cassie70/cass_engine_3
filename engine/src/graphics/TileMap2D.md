# TileMap2D

`TileMap2D` posee su textura, catálogo de tiles, capas, reloj y colliders. Los
ids de tiles y capas son enums; su tipo y valor forman la identidad.

```cpp
TileMap2D map{
  "assets/spritesheet.png", /*tileSize en mundo=*/32.0f,
  {.sourceCell = 16, .texture = {.filter = TextureFilter::Nearest}}
};
map.defineNineSlice(Ground, {16, 17, 18, 32, 33, 34, 48, 49, 50});
map.addLayer(Layer::World, {.z = -20.0f});
map.useLayer(Layer::World);
map.addNineSliceRect(Ground, {-240, 168, 480, 96}, /*baseCell=*/16);
physics.addStaticBoxes(map.colliders(Ground));
```

`tileSize` se mide en píxeles de mundo. `sourceCell` y `baseCell` se miden en
píxeles de la textura. Un nine-slice debe declararse antes de usarlo: la API no
supone que nueve celdas contiguas formen el parche. Las esquinas conservan un
tile de grosor; los tramos centrales se estiran al rectángulo destino.

También se pueden declarar tiles estáticos, animaciones, colocaciones sueltas y
cuadrículas:

```cpp
map.defineTile(Flower, 2);
map.defineAnimation(Foliage, {
  .frames = {0, 1, 2, 3}, .frameDuration = 140ms
});
map.add(Flower, {x, y});
map.addGrid(columns, rows, cells); // TileId{} es un hueco
```

`map.update(dt)` avanza el reloj de todos los tiles animados. `map.draw()` usa
la cámara del `Render::World` activo y ordena por z de capa, conservando el
orden de inserción a igual z.

`colliders(id)` devuelve cajas en píxeles de mundo, fusiona filas y columnas
contiguas y cachea el resultado. El span es válido hasta la siguiente mutación
del mapa; hay que pasarlo a la física antes de modificarlo. La conversión a
metros, incluido el cambio de eje Y, la hace `PhysicsWorld2D::addStaticBoxes`.
