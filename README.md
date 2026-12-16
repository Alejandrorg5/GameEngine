<h1 align="center">GameEngine 2.0</h1>

<p align="center">
  <strong>Editor de escenas 3D · Motores Gráficos · Entrega 2</strong><br>
  C++17 &nbsp;·&nbsp; OpenGL 3.3 &nbsp;·&nbsp; SDL3 &nbsp;·&nbsp; Dear ImGui &nbsp;·&nbsp; Windows x64
</p>

![La avenida de StreetEnvironment al atardecer, con el sol entre los edificios y las lomas del horizonte](docs/imagenes/avenida.png)

<p align="center">
  <a href="#primeros-pasos">Primeros pasos</a> &nbsp;·&nbsp;
  <a href="#recorrido-por-el-editor">Recorrido por el editor</a> &nbsp;·&nbsp;
  <a href="docs/README.md">Manual</a> &nbsp;·&nbsp;
  <a href="#compilación">Compilación</a> &nbsp;·&nbsp;
  <a href="#equipo">Equipo</a>
</p>

En **GameEngine** podemos construir una escena, ajustar la cámara y probar el resultado sin salir
del editor. La escena inicial, **StreetEnvironment**, nos sirve para comprobar cómo cambia la luz
a lo largo del día y qué edificios dibuja el motor desde cada punto de vista.

En esta segunda entrega hemos separado la importación de la ejecución. El editor convierte los
modelos y las texturas en recursos que compartimos entre objetos. **GameRuntime** lee esos
recursos directamente desde `Library` y ejecuta la escena **sin depender de FBX**.

## Primeros pasos

**Con el ZIP de la entrega 2** · Extrae `GameEngine-2.0.0-Windows-x64.zip` completo en una
carpeta con permisos de escritura. Entra en `GameEngine` y abre `GameEngine.exe`.
Necesitas Windows 10 u 11 de 64 bits y un controlador compatible con OpenGL 3.3.

**Desde el repositorio** · El ZIP de **Code → Download ZIP** contiene el código fuente.
Sigue los [pasos de compilación](#compilación) para generar el editor y la biblioteca.

1. **Explora la calle.** Haz clic en un edificio y pulsa **F** con el cursor en la escena.
   Mantén el botón derecho y usa **W A S D** para volar. La rueda acerca o aleja la cámara.
2. **Edita un edificio.** Duplica la selección con **Ctrl+D** y arrastra un eje para separar
   la copia. Usa **W**, **E** y **R** para mover, rotar y escalar. Activa **Snap** para ir por pasos.
3. **Prueba la escena.** Pulsa **Play** para ver la cámara activa. **Pause** detiene el reloj
   y **Stop** recupera la escena tal como estaba antes de empezar la simulación.

> **Guardado** · En modo edición, **Ctrl+S** escribe un único archivo `Project.scene` junto
> al ejecutable. Al volver a abrir el editor, usa **Ctrl+O** para recuperar tu trabajo.

## Recorrido por el editor

| Edición de la escena | Visibilidad y octree |
| :---: | :---: |
| [![Edificio seleccionado con el manipulador y sus componentes](docs/imagenes/editor.png)](docs/imagenes/editor.png) | [![Celdas del octree y cajas clasificadas por la cámara activa](docs/imagenes/octree.png)](docs/imagenes/octree.png) |

### Qué dibuja la cámara

En **Editor view**, activa **Debug → Octree** y **Frustum colors**. Las celdas azules muestran
cómo dividimos el espacio. Las cajas **verdes** quedan dentro del campo de visión de la cámara
de juego, las **amarillas** cruzan su límite y las **rojas** quedan fuera.

Abre **View → Rendering statistics** y alterna **Debug → Cull from game camera** sin mover
el visor. Compara las mallas dibujadas, las descartadas y el número de triángulos. Así puedes
ver el efecto del *frustum culling* desde fuera de la cámara.

### Un día en StreetEnvironment

| 10:00 · Mañana | 17:39 · Atardecer | 22:00 · Noche |
| :---: | :---: | :---: |
| ![Sombras de la mañana en la plaza](docs/imagenes/dia.png) | ![Sol sobre las lomas al atardecer](docs/imagenes/tarde.png) | ![Luz lunar en los tejados y el pavimento](docs/imagenes/noche.png) |

Las tres capturas comparten encuadre. Para repetir la comparación, cambia a **Game view**,
abre **View → Environment** y ajusta **Direction** a **122°**. Mueve **Time** o pulsa
**Play** con **Advance during Play** activado. A la velocidad inicial, un día dura **48 segundos**.

Generamos el cielo, las nubes, las estrellas y las dos líneas de relieve en el propio motor.
La niebla suaviza el horizonte y, de noche, una luz lunar simulada da volumen a las fachadas.

### Del archivo original al juego

| Etapa | Qué ocurre |
| --- | --- |
| **`Assets/`** | Importamos modelos y texturas. Cada archivo conserva su identificador y sus ajustes en un `.meta`. |
| **`Library/`** | Generamos jerarquías `.model`, mallas `.mesh` y texturas `.tex`. Las instancias comparten recursos. |
| **`GameRuntime.exe`** | Cargamos la escena con su biblioteca, sin el editor, los FBX ni los decodificadores de imágenes. |

Para comprobarlo, duplica un edificio y busca su textura en **Assets → Show usage**.
En **Used by** podrás saltar del original a la copia y comprobar que usan la misma textura.

**[Abrir el manual del editor →](docs/README.md)**

Controles, cámaras, importación, depuración, extras de la E2 y límites conocidos.

## Compilación

Usamos **CMake 3.21 o posterior**, **Ninja**, **MSVC con C++17**, **Windows SDK** y **vcpkg**.
Define `VCPKG_ROOT` y abre una terminal de desarrollo x64 de Visual Studio en la raíz del proyecto.

<details>
<summary><strong>Editor, pruebas y ZIP de la entrega</strong></summary>

```powershell
cmake --preset vcpkg -DENGINE_CHECKS=ON
cmake --build --preset release
ctest --test-dir build/E2 --output-on-failure
cpack --config build/E2/CPackConfig.cmake -C Release
```

El editor queda en `build/E2/GameEngine.exe` y el paquete en
`build/E2/GameEngine-2.0.0-Windows-x64.zip`. La compilación trabaja con una copia de
`Assets`. Para conservar los recursos en el repositorio, añade los originales y sus `.meta`
a la carpeta `Assets` del código fuente. Generamos `Library` en cada instalación de desarrollo.

</details>

<details>
<summary><strong>Juego independiente sin el editor</strong></summary>

```powershell
cmake --preset vcpkg -B build/game -DBUILD_EDITOR=OFF
cmake --build build/game --target GameRuntime
cmake --install build/game --prefix build/runtime
```

Durante la compilación, **Bake** convierte los originales. Abre
`build/runtime/GameEngine/GameRuntime.exe` para ejecutar la calle inicial.
Para jugar una escena guardada, coloca `Project.scene` junto al ejecutable y conserva
la carpeta `Library` que contiene sus recursos.

</details>

## Equipo

**[Hugo Escobar](https://github.com/HuggoESC)** &nbsp;·&nbsp; **[Alejandro Rodriguez](https://github.com/Alejandrorg5)**

StreetEnvironment y Baker House proceden del material de la asignatura.
El coche es de [Kenney Car Kit](https://kenney.nl/assets/car-kit) y el sillón de
[KayKit Furniture Bits](https://github.com/KayKit-Game-Assets/KayKit-Furniture-Bits-1.0).
Ambos recursos se distribuyen bajo CC0. El ZIP incluye las licencias de las bibliotecas en `Licenses`.

[Licencia MIT](LICENCE.md) · [Repositorio](https://github.com/Alejandrorg5/GameEngine) · [Historial de versiones](https://github.com/Alejandrorg5/GameEngine/releases)
