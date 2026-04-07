build env:
   pio run -e {{env}}

upload env:
   pio run -e {{env}} -t upload

monitor env:
   pio device monitor -e {{env}} 