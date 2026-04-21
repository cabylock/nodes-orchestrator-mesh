build env="":
   if [ -z "{{env}}" ]; then \
      pio run; \
   else \
      pio run -e {{env}}; \
   fi

upload env="":
   if [ -z "{{env}}" ]; then \
      pio run -t upload; \
   else \
      pio run -e {{env}} -t upload; \
   fi

monitor env:
   pio device monitor -e {{env}} 

config env:
   pio run -e {{env}} -t menuconfig; \

clean env="":
   if [ -z "{{env}}" ]; then \
      pio run  -t clean; \
   else \
      pio run -e {{env}} -t clean; \
   fi

check port :
   esptool -p {{port}} flash_id

run_server:
   cd web/be && bunx nx serve api
