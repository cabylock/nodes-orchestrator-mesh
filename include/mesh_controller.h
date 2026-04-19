
#include <painlessMesh.h>


void mesh_init(painlessMesh* mesh);

void receivedCallback(uint32_t from, String &msg);
void newConnectionCallback(uint32_t nodeId);
void changedConnectionCallback();
void nodeTimeAdjustedCallback(int32_t offset);

uint32_t extract_root_id(painlessmesh::protocol::NodeTree tree) ; 