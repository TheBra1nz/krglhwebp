WebP plugin for Kirikiri
========================

This plugin lets Kirikiri Z read and write WebP images.

Windows x64
-----------

Use this build with the ``x64-windows-win`` preset of ``krkrz_dev``. Its WIN
plugin interface uses ``IStream``. The SDL and LIB variants use a different
graphics interface.

1. Put ``krglhwebp.dll`` in the ``plugin64`` directory beside ``krkrz64.exe``.
   Check the executable directory and ``system`` for an older copy with the same
   name, as those locations take precedence. The DLL includes libwebp.
2. Load it before using WebP images in your startup script::

       Plugins.link("krglhwebp.dll");

3. Use the regular image methods. For example::

       var image = new Bitmap("background.webp");
       image.save(System.dataPath + "copy.webp", "webp", %[lossless: 1]);

To check a Windows installation, open ``tests/smoke`` as a project with the
engine. It checks a 28-byte transparent image, saves with and without encoding
options, compares lossless color and alpha, and unloads and reloads the DLL.
It writes ``krglhwebp-smoke-default.webp`` and ``krglhwebp-smoke-lossless.webp``
to ``System.dataPath`` and displays a success message when the checks pass.

Build the DLL by itself
-----------------------

Use Visual Studio 2022 with Desktop development with C++, CMake 3.20 or
newer, Git and a bootstrapped vcpkg checkout. Set ``VCPKG_ROOT`` to that
checkout. Run these commands from this repository::

    cmake --preset x64-windows-win
    cmake --build --preset x64-windows-win
    cmake --install build/x64-windows-win --config Release --prefix dist

The output is ``dist/plugin64/krglhwebp.dll``. This build uses the static
vcpkg triplet and fetches the ``wamsoft/tp_stub`` revision pinned by
``TheBra1nz/krkrz_dev`` at ``688c559``. To use your own engine checkout,
add ``-DTPSTUB_DIR=C:/path/to/krkrz_dev/src/plugins/tp_stub`` to the
configure command. The CMake build does not need the legacy submodules.

Build with krkrz_dev
--------------------

Place this repository under ``src/plugins/krglhwebp``. From the root of
``krkrz_dev`` in an x64 Visual Studio developer shell, run::

    cmake --preset x64-windows-win -DTVP_PLUGINS=krglhwebp
    cmake --build build/x64-windows-win --config Release --target krglhwebp

This adds to the engine's default plugins. If you already set
``TVP_PLUGINS``, append ``krglhwebp`` to that semicolon-separated list.
The engine merges the vcpkg manifest, uses its own ``tp_stub`` and installs
the DLL into ``plugin64`` during the normal engine installation. Keep this
plugin out of ``TVP_PLUGINS_STATIC``.

Legacy Makefile
---------------

For the original MinGW build, initialize the submodules and run ``make``
for the default 32-bit target or ``make TARGET_ARCH=intel64`` for the
legacy 64-bit target. These use ``tp_stubz`` and the bundled libwebp revision.

License
-------

This project is licensed under the MIT license. Please read the
``LICENSE`` file for more information.
