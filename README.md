# paio-examples

Example projects for [PAIO](https://autosar.io/products/paio). Each folder is a PAIO project: open the
folder with **Project > Open Project** in PAIO.

| Project | Platform | What it shows |
|---|---|---|
| [adaptive-platform/AUTOSAR_AP_FUNDAMENTAL](adaptive-platform/AUTOSAR_AP_FUNDAMENTAL) | Adaptive | One HPC with adaptive applications, state management, PARA code generation, the PARA vECU |
| [classic-platform/AUTOSAR_CP_FUNDAMENTAL](classic-platform/AUTOSAR_CP_FUNDAMENTAL) | Classic | One ECU, three SW-Cs on one CAN bus, PRTE code generation, the PRTE vECU |
| [classic-platform/CAN](classic-platform/CAN) | Classic | Two ECUs exchanging commands and status over CAN |
| [classic-platform/LIN](classic-platform/LIN) | Classic | A LIN master with two slaves and a CAN diagnostic gateway |
| [classic-platform/SOMEIP](classic-platform/SOMEIP) | Classic | Two ECUs providing and consuming SOME/IP services over Ethernet |
| [system/ZONAL_ARCHITECTURE](system/ZONAL_ARCHITECTURE) | Classic + Adaptive | A zonal architecture: one AP HPC, three CP zones, seven CP edge ECUs, SOME/IP, CAN FD |
| [system/ZONAL_SIMU](system/ZONAL_SIMU) | Classic + Adaptive | A hands-on guide: service communication, a CAN-to-SOME/IP gateway, the vECU build and the Network Simulation (`doc/guide/index.html`) |

A project's README describes its design and how to build and run it.
