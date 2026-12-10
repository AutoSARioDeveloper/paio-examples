# paio-examples

Example projects for [PAIO](https://autosar.io/products/paio). Each folder is a PAIO project: open the
folder with **Project > Open Project** in PAIO.

## What you need

| | What it is | Get it |
|---|---|---|
| **PAIO** | The AUTOSAR / SDV IDE that opens these projects (1.2.0 or later) | Download from [autosar.io/support](https://autosar.io/support) (product page: [autosar.io/products/paio](https://autosar.io/products/paio)) |
| **PRTE vECU** | The Docker image that builds and runs the Classic Platform ECUs (PRTE code) | Sign in at [autosar.io/support](https://autosar.io/support), press DOWNLOAD and run the `docker login` / `docker pull` commands it shows |
| **PARA vECU** | The Docker image that builds and runs the Adaptive Platform HPCs (PARA code) | The same page, the PARA vECU entry |
| **Docker** | Runs the vECU images (Docker Desktop on Windows and macOS) | [docker.com](https://www.docker.com/products/docker-desktop/) |

Design and code generation need PAIO only. Building and running the code needs the vECU of the
platform: the `classic-platform` projects the PRTE vECU, the `adaptive-platform` project the PARA
vECU, `system/ZONAL_ARCHITECTURE` both, `system/ZONAL_SIMU` the PRTE vECU (its HPC runs as a
model in the Network Simulation). In PAIO, the **vECU** item of the left bar shows whether each image
is present and opens the project in its vECU.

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
