# GameEngine 2.0

Editor de escenas 3D para la segunda entrega de Motores Gráficos. Al iniciar el editor cargamos la calle de **StreetEnvironment**. Podemos editar sus edificios, cambiar la cámara, guardar una escena y probarla sin perder los cambios anteriores a la simulación.

[Repositorio del proyecto](https://github.com/Alejandrorg5/GameEngine) · [Versiones publicadas](https://github.com/Alejandrorg5/GameEngine/releases)

| Integrante | GitHub |
| --- | --- |
| Hugo Escobar | [HuggoESC](https://github.com/HuggoESC) |
| Alejandro Rodriguez | [Alejandrorg5](https://github.com/Alejandrorg5) |

## Arranque en Windows x64

1. Extrae el ZIP completo en una carpeta con permisos de escritura. Necesitas Windows 10 u 11 y un controlador compatible con OpenGL 3.3.
2. Entra en **GameEngine** y ejecuta **GameEngine.exe**. Conserva junto a él las DLL, `config.xml`, `Assets` y `Library`.
3. Prueba a seleccionar un edificio y pulsa **F**. Verás su caja naranja, el manipulador y los componentes en **Inspector**. Puedes mover los paneles arrastrando sus pestañas y abrirlos de nuevo desde **View**.

## Navegación y edición

| Acción | Control |
| --- | --- |
| Seleccionar una malla o dejar de seleccionar | Clic en la geometría o en el fondo de **Scene** |
| Enfocar la selección | **F** con el cursor en la escena |
| Volar y mirar | Botón derecho, movimiento del ratón y **W A S D**. Mantén **Mayús** para ir más rápido |
| Orbitar y acercarse | **Alt** y arrastre izquierdo para orbitar. Rueda para acercar o alejar |
| Volver a la vista inicial | **Debug → Reset editor view** |
| Mover, rotar y escalar | **W**, **E**, **R** sin pulsar el botón derecho, o controles del visor. Arrastra los ejes del manipulador |
| Cambiar de espacio | **Local / World** para movimiento y rotación. La escala es local |
| Escribir valores | **Inspector → Transform**. Usa **Ctrl** y clic para escribir en un campo de arrastre |
| Crear objetos | **Create** ofrece un objeto vacío, cámara, cubo, esfera, pirámide y cilindro |
| Añadir un hijo | **+ Child** en Inspector o clic derecho en el padre y **New child** |
| Cambiar de padre | Arrastra el objeto sobre el nuevo padre en **Hierarchy** o usa **Parent** en Inspector. Para soltarlo en la raíz elige **Scene** |
| Eliminar | **Supr**, **Delete** o clic derecho. Si hay hijos se pide confirmación antes de eliminar la rama |
| Editar componentes | **Components** permite añadir o quitar Transform, Mesh, Texture y Camera |
| Guardar y abrir | **Ctrl+S** y **Ctrl+O** o menú **File**. El archivo es `Project.scene`, junto al ejecutable |

Al cambiar de padre conservamos la transformación mundial. Rechazamos ciclos, matrices no invertibles y cambios que necesitan deformación por cizalla. Si ocurre, revisa la escala del padre. Eliminar un objeto de la escena conserva los archivos de origen.

## Cámara y simulación

- Selecciona **Main Camera** en Hierarchy. Ajusta el campo de visión vertical (**FOV**), los planos **Near / Far** y el descarte por frustum. **Align to editor view** copia la posición y orientación del visor. Si añades otra cámara, usa **Make active** para elegirla.
- El botón **Editor view / Game view** cambia de cámara. **Play** guarda una copia en memoria y pasa a la cámara activa. **Pause** detiene el reloj y las actualizaciones de componentes. **Resume** continúa y **Stop** restaura la escena, la selección y la vista de edición.
- Para comprobar la restauración, pulsa **Play**, vuelve a la vista del editor, mueve o elimina un edificio y pulsa **Stop**. El reloj debe volver a cero y el edificio debe recuperar su estado original.
- El guardado usa un solo archivo. Guarda antes de salir. Al abrir el editor volvemos a la calle inicial, así que para recuperar tu trabajo usa **Ctrl+O**. Si falta un recurso, la carga falla y la escena abierta se conserva.

## Assets y recursos compartidos

Arrastra archivos **FBX, PNG, JPG, JPEG, TGA, BMP o DDS** desde el Explorador a la ventana. Copiamos los archivos externos a `Assets/Imports`. Un FBX se añade a la escena. Una textura se aplica a la selección y las mallas de sus hijos. Si no hay selección, queda disponible en Assets. Para modelos con texturas externas conserva sus carpetas al importar.

- **Assets** permite recorrer carpetas, desplegar los FBX y ver sus mallas. Haz doble clic en un modelo o usa **Add to scene** para crear una instancia.
- En Inspector elige un recurso de los desplegables **Mesh** y **Texture**, o arrástralo desde Assets hasta el desplegable correspondiente. Si falta el componente, añádelo primero. Puedes previsualizar la textura, activar el damero y mostrar normales.
- Las cifras entre corchetes cuentan referencias activas. En un FBX suman las de sus subrecursos. Al usar una misma malla o textura en varios objetos compartimos los datos y la memoria gráfica. Al soltar la última referencia liberamos el recurso.
- Selecciona un archivo en Assets y desplázate por sus opciones. **Apply and reimport** guarda la escala, conversión de ejes y exclusión de cámaras y luces, o el filtrado, repetición y volteo horizontal y vertical. Las opciones de jerarquía se ven al añadir una instancia nueva. Los cambios de textura se ven en las instancias activas.
- **Refresh** vuelve a leer Assets. **Rebuild Library** regenera los recursos a partir de los originales y sus `.meta`. También comprobamos los archivos al arrancar.
- **Delete file** borra la copia de Assets, su `.meta` y sus archivos generados tras pedir confirmación. Primero libera las referencias activas. Una escena guardada puede seguir necesitando ese recurso. Conserva la calle original para el arranque.
- Durante la simulación se bloquean el guardado, la carga y los cambios de archivos. Las ediciones en memoria se descartan con **Stop**.

## Comprobar la optimización

En **Debug**, activa **Bounding boxes** y **Octree** para ver las cajas de las mallas y las celdas espaciales. Con **Last pick ray**, selecciona un objeto y mueve la cámara para ver el rayo. Primero consultamos el octree y después comprobamos los triángulos candidatos para elegir el impacto más cercano.

Para observar el descarte desde fuera, activa **Game camera frustum** y **Cull from game camera** en la vista del editor. Mueve la cámara de juego o cambia sus planos. Compara el número de mallas visibles de la barra superior con el total al desactivar **Frustum culling** en su componente. El contador corresponde a la vista principal. El mapa de sombras usa la vista de la luz.

## Extras de la E2

### Edición y recursos

- En **Hierarchy**, busca por nombre. Conservamos visibles los padres para localizar el objeto.
  En **Assets** puedes buscar un archivo o una malla y filtrar por tipo.
- Con **Ctrl+D** o **Duplicate** en el menú contextual copiamos el objeto y sus hijos en la
  misma posición. Mueve la copia para separarla del original. Ambos comparten los recursos.
- Activa **Snap** o mantén **Ctrl** al arrastrar el manipulador. El desplegable permite elegir
  pasos distintos para mover, rotar y escalar.
- En **Assets**, selecciona una malla dentro de un modelo o pulsa **Show usage** en una textura.
  Mostramos el UID, los tamaños, la memoria estimada y las referencias. Pulsa sobre un nombre
  de **Used by** para seleccionar ese objeto en la escena.

### Cámara y rendimiento

- Selecciona una cámara en la vista del editor para ver su encuadre en una miniatura.
  Puedes ocultarla desde **View → Camera preview**.
- Con **Debug → Frustum colors** clasificamos las cajas respecto a la cámara de juego activa.
  El verde indica que están dentro, el amarillo que cruzan el límite y el rojo que están fuera.
  La clasificación funciona incluso con el descarte desactivado.
- En **View → Rendering statistics** se pueden comparar las mallas descartadas y los triángulos
  de la vista principal al activar y desactivar **Cull from game camera**. Contamos las llamadas
  de dibujo de mallas y sombras por separado. Excluimos la miniatura, el cielo y la interfaz.
  Estimamos la memoria de los vértices, índices y texturas con sus niveles de detalle una sola
  vez por recurso compartido.

### Entorno

En **View → Environment** puedes probar estos ajustes y guardarlos con la escena.

- **Skybox** genera el cielo, el sol, las nubes y las estrellas sin archivos adicionales.
  Prueba **Clear**, **Cloudy**, **Sunset** y **Night**, o desactívalo para usar un fondo plano.
- **Advance during Play** hace avanzar la hora y cambia la iluminación y las sombras.
  Por defecto, cada segundo equivale a media hora y un día completo dura 48 segundos.
  **Pause** congela la hora y **Stop** recupera los ajustes previos a la simulación.
- **Fog** permite ajustar el color, la distancia de inicio y la densidad de la niebla.

Al abrir escenas anteriores conservamos el fondo plano y dejamos el ciclo desactivado.

## Notas técnicas y extras

- En `Library`, los archivos `.model` describen nodos, transformaciones y referencias en XML. Los `.mesh` contienen la cabecera MSH2, vértices e índices. Los `.tex` contienen la cabecera TEX2, dimensiones, parámetros de muestreo y píxeles RGBA. Los UID de los archivos `.meta` mantienen los enlaces al reconstruir la biblioteca.
- **GameRuntime** ejecuta la escena sin el editor, los FBX ni los decodificadores de imágenes. Lee `Project.scene` si está presente. Si no, abre la calle inicial. Para mover una escena a otra instalación hay que conservar su Library correspondiente.
- Hemos añadido sombras direccionales con **Debug → Sun shadows**, tinte y un patrón de pavimento para las tres superficies sin textura de la calle. El área de sombras está centrada en la calle. **View → Configuration** permite ajustar fondo, rejilla, alambre, sincronización vertical, límite de FPS y controles de cámara.
- No hay deshacer general. Los parámetros de importación que permiten conservar las luces mantienen sus nodos y transformaciones. La iluminación directa del visor procede del sol configurable en **Environment**.

## Compilación desde el repositorio

Usa CMake 3.21 o posterior, Ninja, MSVC con C++17, Windows SDK y vcpkg. Define `VCPKG_ROOT` y abre una terminal de desarrollo x64 de Visual Studio.

```powershell
cmake --preset vcpkg -DENGINE_CHECKS=ON
cmake --build --preset release
ctest --test-dir build/E2 --output-on-failure
cpack --config build/E2/CPackConfig.cmake -C Release
```

El ZIP se genera en `build/E2/GameEngine-2.0.0-Windows-x64.zip`. La compilación trabaja con una copia de Assets en el directorio de salida. Para conservar cambios en el repositorio, añade los originales y sus `.meta` a la carpeta Assets del código fuente. Library se genera localmente.

Para generar solo la distribución del juego, el conversor **Bake** prepara la biblioteca durante la compilación.

```powershell
cmake --preset vcpkg -B build/game -DBUILD_EDITOR=OFF
cmake --build build/game --target GameRuntime
cmake --install build/game --prefix build/runtime
```

## Créditos

StreetEnvironment y Baker House proceden del material de la asignatura. El coche es de [Kenney Car Kit](https://kenney.nl/assets/car-kit) y el sillón de [KayKit Furniture Bits](https://github.com/KayKit-Game-Assets/KayKit-Furniture-Bits-1.0), ambos CC0. Consulta `LICENCE.md` y la carpeta `Licenses` para las licencias del proyecto y sus bibliotecas.
