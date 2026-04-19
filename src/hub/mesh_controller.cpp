#include "mesh_controller.h"
#include "rgb_led.h"
#include "config.h"

#include <Arduino.h>
#include <map>

Scheduler userScheduler;

std::map<String, uint32_t> node_dict;

Task* broadcastTask;
uint32_t extract_root_id(painlessmesh::protocol::NodeTree tree) {
    if (tree.root) return tree.nodeId;
    for (auto&& sub : tree.subs) {
        auto id = extract_root_id(sub);
        if (id != 0) return id;
    }
    return 0;
}

void mesh_init(painlessMesh* mesh)
{
    broadcastTask = new Task(10000 * TASK_MILLISECOND, TASK_ONCE, [mesh]() {
        String msg = "Hello from root node!";
        mesh->sendBroadcast(msg);
    }, &userScheduler, true);


    mesh->setDebugMsgTypes(ERROR | STARTUP | CONNECTION);  

    mesh->init(MESH_PREFIX, MESH_PASSWORD, &userScheduler, MESH_PORT);
    mesh->stationManual(WIFI_SSID, WIFI_PASSWORD);
    mesh->setHostname("MeshHub");
    
    mesh->setRoot(true);
    mesh->setContainsRoot(true);

    mesh->onReceive(&receivedCallback);
    mesh->onNewConnection(&newConnectionCallback);
    mesh->onChangedConnections(&changedConnectionCallback);
    mesh->onNodeTimeAdjusted(&nodeTimeAdjustedCallback);
}


void receivedCallback(uint32_t from, String &msg) {
    Serial.printf("Hub received from %u msg=%s\n", from, msg.c_str());
    
    if (msg.startsWith(JOIN_FLAG)) {
        String nodeName = msg.substring(FLAG_LENGTH); // length of "JOIN_NODE_"
        node_dict[nodeName] = from;
        Serial.printf("Registered Node: %s -> %u\n", nodeName.c_str(), from);
    }
    
    blinkLed(RGB_CYAN);
}

void newConnectionCallback(uint32_t nodeId) {
    Serial.printf("New Connection, nodeId = %u\n", nodeId);
    blinkLed(RGB_BLUE);
}

void changedConnectionCallback() {
    Serial.printf("Changed connections\n");
    blinkLed(RGB_YELLOW);
}

void nodeTimeAdjustedCallback(int32_t offset) {
}
