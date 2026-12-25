add_library(qhull STATIC
    vendor/geom.c
    vendor/geom2.c
    vendor/global.c
    vendor/io.c
    vendor/mem.c
    vendor/merge.c
    vendor/poly.c
    vendor/poly2.c
    vendor/qhull.c
    vendor/qset.c
    vendor/stat.c
    vendor/user.c
)

target_include_directories(qhull PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/vendor
)
