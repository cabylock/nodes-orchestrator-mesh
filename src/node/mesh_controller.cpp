#include "mesh_controller.h"
#include "rgb_led.h"
#include "config.h"

#include <Arduino.h>

Scheduler userScheduler;

uint32_t extract_root_id(painlessmesh::protocol::NodeTree tree) {
    if (tree.root) return tree.nodeId;
    for (auto&& sub : tree.subs) {
        auto id = extract_root_id(sub);
        if (id != 0) return id;
    }
    return 0;
}

#define NODE_NAME "node_1"

Task* txTask;

void mesh_init(painlessMesh* mesh)
{   
    txTask = new Task(1000 * TASK_MILLISECOND, TASK_FOREVER, [mesh]() {
        uint32_t currentRootId = extract_root_id(mesh->asNodeTree());

        if (currentRootId != 0) {
            String msg = JOIN_FLAG + String(NODE_NAME);
            mesh->sendSingle(currentRootId, msg);
            if (txTask) txTask->disable(); // Only send once successfully
        }
    }, &userScheduler, true);


    mesh->setDebugMsgTypes(ERROR | STARTUP | CONNECTION);  
    mesh->init(MESH_PREFIX, MESH_PASSWORD, &userScheduler, MESH_PORT);

    mesh->onReceive(&receivedCallback);
    mesh->onNewConnection(&newConnectionCallback);
    mesh->onChangedConnections(&changedConnectionCallback);
    mesh->onNodeTimeAdjusted(&nodeTimeAdjustedCallback);
}


void receivedCallback(uint32_t from, String &msg) {
    Serial.printf("Node received from %u msg=%s\n", from, msg.c_str());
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
