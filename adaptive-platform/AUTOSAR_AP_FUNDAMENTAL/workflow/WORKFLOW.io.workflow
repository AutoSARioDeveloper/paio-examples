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
    }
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
        "x": 500,
        "y": 40
      },
      "enabled": true,
      "params": {
        "target-nodes": "HPC"
      }
    },
    {
      "id": "aa-design",
      "type": "design.aa",
      "type-version": 1,
      "name": "AA Design",
      "position": {
        "x": 269,
        "y": 346
      },
      "enabled": true,
      "params": {
        "composition": "HPC"
      }
    },
    {
      "id": "config-fc",
      "type": "config.functional-cluster",
      "type-version": 1,
      "name": "Functional Cluster Config",
      "position": {
        "x": 532,
        "y": 346
      },
      "enabled": true,
      "params": {
        "targets": [
          "HPC"
        ]
      }
    },
    {
      "id": "design-review",
      "type": "design.review",
      "type-version": 1,
      "name": "Design Review",
      "position": {
        "x": 809,
        "y": 347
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
        "x": 267,
        "y": 500
      },
      "enabled": true,
      "params": {
        "targets": [
          "HPC"
        ]
      }
    },
    {
      "id": "codegen",
      "type": "codegen.autosar",
      "type-version": 1,
      "name": "AUTOSAR Code Generation",
      "position": {
        "x": 518,
        "y": 500
      },
      "enabled": true,
      "params": {
        "targets": [
          "HPC"
        ]
      }
    },
    {
      "id": "verification-report",
      "type": "report.verification",
      "type-version": 1,
      "name": "Verification Report",
      "position": {
        "x": 824,
        "y": 493
      },
      "enabled": true,
      "params": {
        "targets": [
          "HPC"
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
        "node": "aa-design",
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
        "node": "aa-design",
        "port": "in"
      }
    },
    {
      "from": {
        "node": "aa-design",
        "port": "out"
      },
      "to": {
        "node": "config-fc",
        "port": "in"
      }
    },
    {
      "from": {
        "node": "diagnostic-design",
        "port": "out"
      },
      "to": {
        "node": "config-fc",
        "port": "in"
      }
    },
    {
      "from": {
        "node": "config-fc",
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
        "node": "aa-design",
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
        "node": "verification-report",
        "port": "in"
      }
    },
    {
      "from": {
        "node": "codegen",
        "port": "rejected"
      },
      "to": {
        "node": "config-fc",
        "port": "in"
      }
    }
  ],
  "notes": []
}