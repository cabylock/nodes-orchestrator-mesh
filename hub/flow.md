```mermaid
flowchart TD
    Boot["Boot / app_main"] --> SetupLoop["SETUP LOOP"]
    SetupLoop --> AP["Bat WiFi AP: ESP-MESH-SETUP"]
    AP --> WebForm["Mo web server: form nhap config"]
    WebForm --> Wait{"User da nhap config?"}
    Wait -->|Chua| Wait
    Wait -->|Roi| SaveRAM["Luu config vao RAM"]
    SaveRAM --> StopAP["Tat AP + web server"]
    StopAP --> RunLoop["RUN LOOP"]
    RunLoop --> STA["WiFi STA: ket noi router"]
    STA --> Mesh["ESP-MESH Root init"]
    STA --> MQTT["MQTT connect broker"]
    Mesh --> Loop["Main Loop"]
    MQTT --> Loop
    Loop --> RecvMesh["recv data tu mesh nodes"]
    RecvMesh --> PubMQTT["publish len MQTT"]
    Loop --> RecvCmd["recv command tu MQTT"]
    RecvCmd --> SendMesh["forward xuong mesh"]
    PubMQTT --> Loop
    SendMesh --> Loop
```