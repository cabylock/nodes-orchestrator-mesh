build pkg:
    pio run -d {{pkg}}


upload pkg:
    pio run -t upload -d {{pkg}}
    just monitor {{pkg}}

monitor pkg:
    pio device monitor -d {{pkg}}

menuconfig pkg:
    pio run -t menuconfig -d {{pkg}}