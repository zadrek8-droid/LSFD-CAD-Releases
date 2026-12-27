# Arquitectura de LSFD CAD

```mermaid
flowchart LR
    UI["CAD, MDC/MDT, radio y paneles"] --> N["Cliente ASI · WinHTTP"]
    N <-->|WSS · protocolo 1| M["MFC · Node.js"]
    M --> DB[("SQLite")]
    M <-->|Inferencia opcional| I["IRI · llama.cpp"]
    M --> O["Otros clientes · snapshot y delta"]
    G["GTA · red vial y DX9"] --> UI
```

`client/main.cpp` monta los componentes Win32 y DX9. Los módulos comparten el estado CAD para que una actualización de despacho pueda llegar al panel, al MDT y a la radio. `server/src/server.js` valida las solicitudes con `domain.js`, persiste las mutaciones y difunde las revisiones. Cada cliente aplica el delta o solicita `resync` cuando detecta un salto. GPS, render y audio se ejecutan localmente.

Estable: **v1.0.5.7**. Referencia del código privado: `5b40bd2e6e302c51982bc72b205ae3dda1749938`. El tag histórico de GitHub apunta al repositorio de distribución. El vínculo verificable entre la descarga y el archivo local es su SHA-256, indicado en el proceso de publicación.
