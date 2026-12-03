# Third-party notices

The MIT grant in LICENSE covers original TMAP material for which the copyright
holder has the necessary rights. It does not replace more specific third-party
notices or grant rights to external datasets, tools or dependencies.

## Civil calendar algorithms

`src/calendar_condition.cpp` retains attribution to Howard Hinnant's civil
calendar algorithms. The source comment identifies the adapted algorithms as
public domain and links to <https://howardhinnant.github.io/date_algorithms.html>.
That provenance and attribution are retained.

## Optional geometry producer

`tools/requirements-geometry.txt` specifies Shapely 2.1.2 as an optional host-only
dependency. Shapely retains its BSD-3-Clause license:
<https://github.com/shapely/shapely/blob/2.1.2/LICENSE.txt>.
Its dependencies and any separately distributed GEOS binaries retain their own
copyrights and licenses. TMAP's MIT grant does not relicense those components.

## Maps, elevation and other external data

Source datasets and generated data packages retain their applicable terms and
attribution requirements, including OpenStreetMap/ODbL when such data is used.
MIT licensing of TMAP's reader and algorithms does not change a map database's
license or imply permission to redistribute every external input.

This file records known component boundaries. It is not an inventory of every
optional external package a consumer may independently install.
