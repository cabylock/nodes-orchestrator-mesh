#include "helper.h"

#include <string.h>

mesh_addr_t str2mac(const char *input)
{
   mesh_addr_t addr = {0};
   addr.addr[0] = 0x02;

   uint32_t h = 5381;
   const char *p = input;
   while (*p)
   {
      h = ((h << 5) + h) ^ *p++;
   }
   addr.addr[1] = (h >> 24) & 0xFF;
   addr.addr[2] = (h >> 16) & 0xFF;
   addr.addr[3] = (h >> 8) & 0xFF;
   addr.addr[4] = h & 0xFF;
   addr.addr[5] = strlen(input) & 0xFF;

   return addr;
}

uint8_t mac2uint8( uint8_t *mac)
{
   uint8_t result = 0;
   for (int i = 0; i < 6; i++)
   {
      result ^= mac[i];
   }
   return result;
}