#pragma once

/* Start softAP "ESP-NODE-SETUP" + web server for provisioning.
 * Registers GET /, POST /save, POST /test, GET /test/result.
 * Blocks until web_provision_stop() is called (use EventGroup
 * CONFIG_DONE_BIT from node_config.h to signal completion). */
void web_provision_start(void);

/* Stop httpd + softAP */
void web_provision_stop(void);
