# Libosmium

> **This fork** adds four speed-ups to libosmium:
>
> - On sorted PBF files, passes that don't need nodes (or relations) seek past those blocks instead of decompressing them.
> - The thread pool defaults to one thread per core.
> - PBF blocks are decompressed with libdeflate when it's installed.
> - A new Reader option, `osmium::io::untagged_nodes_filter`, lets the PBF reader leave out untagged nodes the caller doesn't need, without building them.
>
> On france.osm.pbf (5.1 GB, 4 cores), `osmium tags-filter` with referenced objects goes from 129 s to 32 s, with byte-identical output. That uses [the osmium-tool fork](https://github.com/cldellow/osmium-tool), which passes the new option.
>
> ### A ready-made `osmium` binary
>
> A static build of [the osmium-tool fork](https://github.com/cldellow/osmium-tool) against this one, for Linux x86-64 (built with its `build-static.sh`). It needs nothing installed:
>
> ```bash
> curl -fLO https://github.com/cldellow/osmium-tool/releases/latest/download/osmium
> ```
>
> ```bash
> chmod +x osmium
> ```
>
> ```bash
> ./osmium --version
> ```
>
> Keep the file named `osmium`: it reads its own name to decide which command to run.
>
> It comes from the [`latest` release](https://github.com/cldellow/osmium-tool/releases/tag/latest) of the osmium-tool fork, which GitHub Actions rebuilds on every push to that fork's master. Each build uses this repository's master at that time; the release notes give both commits. A push here does not start a build: after one, run the osmium-tool fork's Release workflow by hand (Actions, Release, Run workflow).
>
> - `OSMIUM_PBF_SKIP_BLOBS=no` turns off block skipping.
> - `OSMIUM_POOL_THREADS=N` sets the number of decoding threads.
> - To build without libdeflate, configure with `-DOSMIUM_WITHOUT_LIBDEFLATE=ON`.

https://osmcode.org/libosmium

A fast and flexible C++ library for working with OpenStreetMap data.

Libosmium works on Linux, macOS and Windows. You need a 64bit system, 32bit
systems are not supported.

[![Build Status](https://github.com/osmcode/libosmium/actions/workflows/ci.yml/badge.svg)](https://github.com/osmcode/libosmium/actions)
[![Packaging status](https://repology.org/badge/tiny-repos/libosmium.svg)](https://repology.org/metapackage/libosmium)

Please see the [Libosmium manual](https://osmcode.org/libosmium/manual.html)
for more details than this README can provide.


## Prerequisites

You need a C++17 compiler and standard C++ library.

Different parts of Libosmium (and the applications built on top of it) need
different libraries. You DO NOT NEED to install all of them, just install those
you need for your programs.

For details see the [list of
dependencies](https://osmcode.org/libosmium/manual.html#dependencies) in the
manual.

The following external (header-only) libraries are included in the libosmium
repository:
* [gdalcpp](https://github.com/joto/gdalcpp)

Note that [protozero](https://github.com/mapbox/protozero) was included in
earlier versions of libosmium, but isn't any more.


## Directories

* benchmarks: Some benchmarks checking different parts of Libosmium.

* cmake: CMake configuration scripts.

* doc: Config for API reference documentation.

* examples: Osmium example applications.

* include: C/C++ include files. All of Libosmium is in those header files
  which are needed for building Osmium applications.

* test: Tests (see below).


## Building

Osmium is a header-only library, so there is nothing to build for the
library itself.

But there are some tests and examples that can be build. Libosmium uses
cmake:

    mkdir build
    cd build
    cmake ..
    make

This will build the examples and tests. Call `ctest` to run the tests.

For more details see the
[Building Libosmium](https://osmcode.org/libosmium/manual.html#building-libosmium)
chapter in the manual.


## Testing

To download the `osm-testdata` submodule call:

```
git submodule update --init
```

This will enable additional tests.

See the
[Libosmium Manual](https://osmcode.org/libosmium/manual.html#running-tests)
for instructions.


## License

Libosmium is available under the Boost Software License. See LICENSE.


## Authors

Libosmium was mainly written and is maintained by Jochen Topf
(jochen@topf.org). See the git commit log for other authors.

