{
  "$schema-version": "1",
  "metadata": {
    "name": "WORKFLOW",
    "created": "2026-11-11T02:44:57.641Z",
    "modified": "2026-11-11T02:44:57.641Z"
  },
  "settings": {
    "ai-defaults": {
      "provider": "claude",
      "model": "claude-opus-5-5",
      "effort": "medium"
    },
    "vecu-image": "pars.popcornsar.com/prte/vecu:PRTE_vECU_26.12.07_x64"
  },
  "nodes": [
    {
      "id": "input-analysis",
      "type": "input.analysis",
      "type-version": 1,
      "name": "Input Analysis",
      "position": {
        "x": 40,
        "y": 150
      },
      "enabled": true,
      "params": {},
      "start": true
    },
    {
      "id": "system-design",
      "type": "design.system",
      "type-version": 1,
      "name": "System Design",
      "position": {
        "x": 270,
        "y": 150
      },
      "enabled": true,
      "params": {}
    },
    {
      "id": "diagnostic-design",
      "type": "design.diagnostic",
      "type-version": 1,
      "name": "Diagnostic Design",
      "position": {
        "x": 496,
        "y": 100
      },
      "enabled": true,
      "params": {
        "target-nodes": "ECU"
      }
    },
    {
      "id": "swc-design",
      "type": "design.swc",
      "type-version": 1,
      "name": "SWC Design",
      "position": {
        "x": 501,
        "y": 221
      },
      "enabled": true,
      "params": {
        "targets": [
          "ECU"
        ]
      }
    },
    {
      "id": "config-bsw",
      "type": "config.bsw",
      "type-version": 1,
      "name": "BSW Config",
      "position": {
        "x": 732,
        "y": 100
      },
      "enabled": true,
      "params": {
        "targets": [
          "ECU"
        ],
        "base-set": "prte",
        "module-selection": "manual",
        "modules": [
          "Os",
          "Rte",
          "EcuC",
          "Com",
          "PduR",
          "LSduR",
          "Can",
          "CanIf",
          "CanSM",
          "ComM",
          "EcuM",
          "BswM",
          "Dlt",
          "Det",
          "Mcu"
        ]
      }
    },
    {
      "id": "config-swc",
      "type": "config.swc",
      "type-version": 1,
      "name": "SWC + BSW Integration",
      "position": {
        "x": 960,
        "y": 150
      },
      "enabled": true,
      "params": {
        "targets": [
          "ECU"
        ]
      }
    },
    {
      "id": "design-review",
      "type": "design.review",
      "type-version": 1,
      "name": "Design Review",
      "position": {
        "x": 1190,
        "y": 150
      },
      "enabled": true,
      "params": {}
    },
    {
      "id": "arxml-export",
      "type": "convert.arxml-export",
      "type-version": 1,
      "name": "AUTOSAR Export",
      "position": {
        "x": 424,
        "y": 393
      },
      "enabled": true,
      "params": {
        "targets": [
          "ECU"
        ]
      }
    },
    {
      "id": "codegen",
      "type": "codegen.autosar",
      "type-version": 1,
      "name": "AUTOSAR Code Generation",
      "position": {
        "x": 735,
        "y": 393
      },
      "enabled": true,
      "params": {
        "targets": [
          "ECU"
        ]
      }
    },
    {
      "id": "user-code",
      "type": "implement.user-code",
      "type-version": 1,
      "name": "User Code Implementation",
      "position": {
        "x": 269,
        "y": 539
      },
      "enabled": true,
      "params": {
        "platform": "cp",
        "targets": [
          "ECU"
        ]
      }
    },
    {
      "id": "test-code",
      "type": "test.generate",
      "type-version": 1,
      "name": "Test Code Implementation",
      "position": {
        "x": 509,
        "y": 539
      },
      "enabled": true,
      "params": {
        "targets": [
          "ECU"
        ],
        "test-level": "integration"
      }
    },
    {
      "id": "compile",
      "type": "build.compile",
      "type-version": 1,
      "name": "Compile/Build",
      "position": {
        "x": 781,
        "y": 538
      },
      "enabled": true,
      "params": {
        "targets": [
          "ECU"
        ]
      }
    },
    {
      "id": "runtime",
      "type": "verify.runtime-check",
      "type-version": 1,
      "name": "Runtime Check",
      "position": {
        "x": 783,
        "y": 665
      },
      "enabled": true,
      "params": {
        "targets": [
          "ECU"
        ]
      }
    },
    {
      "id": "verification-report",
      "type": "report.verification",
      "type-version": 1,
      "name": "Verification Report",
      "position": {
        "x": 788,
        "y": 789
      },
      "enabled": true,
      "params": {
        "targets": [
          "ECU"
        ]
      },
      "end": true
    }
  ],
  "connections": [
    {
      "from": {
        "node": "input-analysis",
        "port": "knowledge"
      },
      "to": {
        "node": "system-design",
        "port": "in"
      }
    },
    {
      "from": {
        "node": "input-analysis",
        "port": "knowledge"
      },
      "to": {
        "node": "diagnostic-design",
        "port": "in"
      }
    },
    {
      "from": {
        "node": "input-analysis",
        "port": "knowledge"
      },
      "to": {
        "node": "swc-design",
        "port": "in"
      }
    },
    {
      "from": {
        "node": "system-design",
        "port": "out"
      },
      "to": {
        "node": "diagnostic-design",
        "port": "in"
      }
    },
    {
      "from": {
        "node": "system-design",
        "port": "out"
      },
      "to": {
        "node": "swc-design",
        "port": "in"
      }
    },
    {
      "from": {
        "node": "swc-design",
        "port": "out"
      },
      "to": {
        "node": "config-bsw",
        "port": "in"
      }
    },
    {
      "from": {
        "node": "diagnostic-design",
        "port": "out"
      },
      "to": {
        "node": "config-bsw",
        "port": "in"
      }
    },
    {
      "from": {
        "node": "config-bsw",
        "port": "out"
      },
      "to": {
        "node": "config-swc",
        "port": "in"
      }
    },
    {
      "from": {
        "node": "config-swc",
        "port": "out"
      },
      "to": {
        "node": "design-review",
        "port": "in"
      }
    },
    {
      "from": {
        "node": "design-review",
        "port": "approved"
      },
      "to": {
        "node": "arxml-export",
        "port": "in"
      }
    },
    {
      "from": {
        "node": "design-review",
        "port": "rejected"
      },
      "to": {
        "node": "swc-design",
        "port": "in"
      }
    },
    {
      "from": {
        "node": "arxml-export",
        "port": "out"
      },
      "to": {
        "node": "codegen",
        "port": "in"
      }
    },
    {
      "from": {
        "node": "codegen",
        "port": "approved"
      },
      "to": {
        "node": "user-code",
        "port": "in"
      }
    },
    {
      "from": {
        "node": "codegen",
        "port": "rejected"
      },
      "to": {
        "node": "config-bsw",
        "port": "in"
      }
    },
    {
      "from": {
        "node": "user-code",
        "port": "out"
      },
      "to": {
        "node": "test-code",
        "port": "in"
      }
    },
    {
      "from": {
        "node": "test-code",
        "port": "out"
      },
      "to": {
        "node": "compile",
        "port": "in"
      }
    },
    {
      "from": {
        "node": "compile",
        "port": "approved"
      },
      "to": {
        "node": "runtime",
        "port": "in"
      }
    },
    {
      "from": {
        "node": "compile",
        "port": "rejected"
      },
      "to": {
        "node": "user-code",
        "port": "in"
      }
    },
    {
      "from": {
        "node": "runtime",
        "port": "approved"
      },
      "to": {
        "node": "verification-report",
        "port": "in"
      }
    },
    {
      "from": {
        "node": "runtime",
        "port": "rejected"
      },
      "to": {
        "node": "user-code",
        "port": "in"
      }
    },
    {
      "from": {
        "node": "verification-report",
        "port": "rejected"
      },
      "to": {
        "node": "test-code",
        "port": "in"
      }
    }
  ],
  "notes": []
}