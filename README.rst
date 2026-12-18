WebP plugin for Kirikiri
========================

This plugin lets Kirikiri Z read and write WebP images.

Windows x86 and x64
-------------------

Choose the DLL that matches the engine executable. Both builds include
libwebp and use the WIN graphics interface with ``IStream``. The SDL and
LIB variants use a different interface.

===================  ===============  ==========================
Engine preset        Executable       DLL relative to executable
===================  ===============  ==========================
``x86-windows-win``  ``krkrz.exe``    ``plugin/krglhwebp.dll``
``x64-windows-win``  ``krkrz64.exe``  ``plugin64/krglhwebp.dll``
===================  ===============  ==========================

1. If installing manually, copy the DLL to the matching directory above.
   Check the executable directory and ``system`` for an older copy with the same
   name, as those locations take precedence.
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

    cmake --preset x86-windows-win
    cmake --build --preset x86-windows-win
    cmake --install build/x86-windows-win --config Release --prefix dist

    cmake --preset x64-windows-win
    cmake --build --preset x64-windows-win
    cmake --install build/x64-windows-win --config Release --prefix dist

Either block can be run independently. Both install under ``dist`` using
the directories above. Each uses its matching static vcpkg triplet
and fetches the ``wamsoft/tp_stub`` revision pinned by
``TheBra1nz/krkrz_dev`` at ``688c559``. To use your own engine checkout,
add ``-DTPSTUB_DIR=C:/path/to/krkrz_dev/src/plugins/tp_stub`` to the
configure command. The CMake build does not need the legacy submodules.

To test a DLL, add ``-DBUILD_TESTING=ON`` when configuring, build, then run
``ctest --test-dir build/x86-windows-win -C Release --output-on-failure``
(substitute ``x64-windows-win`` for 64-bit). The test loads the DLL, registers
its image handlers, decodes the transparent fixture and unlinks the plugin.

Build with krkrz_dev
--------------------

In a ``krkrz_dev`` checkout that lists ``src/plugins/krglhwebp`` in
``.gitmodules``, both WIN presets build the DLL by default. From the engine
root in the matching Visual Studio developer shell, run the following
for x86 or replace ``x86`` with ``x64`` for 64-bit::

    git submodule update --init --recursive
    cmake --preset x86-windows-win
    cmake --build --preset x86-windows-win --config Release
    cmake --install build/x86-windows-win --config Release --prefix bin

The engine merges the vcpkg manifest and uses its own ``tp_stub``. To rebuild
just the DLL, add ``--target krglhwebp`` to the build command.

For older checkouts without the submodule, put this repository under
``src/plugins/krglhwebp`` and append ``krglhwebp`` to ``TVP_PLUGINS`` at
configure time (for example, ``-DTVP_PLUGINS=krglhwebp``). Keep this DLL
out of ``TVP_PLUGINS_STATIC``.

Legacy Makefile
---------------

For the original MinGW build, initialize the submodules and run ``make``
for the default 32-bit target or ``make TARGET_ARCH=intel64`` for the
legacy 64-bit target. These use ``tp_stubz`` and the bundled libwebp revision.

License
-------

This project is licensed under the MIT license. Please read the
``LICENSE`` file for more information.
