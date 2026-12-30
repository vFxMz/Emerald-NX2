/* Emerald NX2's Switch 2 defaults, carried inside the loader: the same files
 * the package ships (switch_port/settings.txt, resolution.txt). Paths are from
 * the build folder; `make clean` after editing them. */
.section .rodata
.global default_settings
.global default_settings_end
default_settings:
    .incbin "../../settings.txt"
default_settings_end:

.global default_resolution
.global default_resolution_end
default_resolution:
    .incbin "../../resolution.txt"
default_resolution_end:
