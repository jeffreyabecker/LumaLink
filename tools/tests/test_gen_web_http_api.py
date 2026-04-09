from __future__ import annotations

import json
import sys
import tempfile
import unittest
from pathlib import Path


TOOLS_ROOT = Path(__file__).resolve().parents[1]
if str(TOOLS_ROOT) not in sys.path:
    sys.path.insert(0, str(TOOLS_ROOT))

from gen_web_http_api import generate_web_http_api


def write_json(path: Path, payload: object) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(payload, indent=2) + "\n", encoding="utf-8")


class GenerateWebHttpApiTests(unittest.TestCase):
    def setUp(self) -> None:
        self.temp_dir = tempfile.TemporaryDirectory()
        self.repo_root = Path(self.temp_dir.name)

    def tearDown(self) -> None:
        self.temp_dir.cleanup()

    def test_generate_web_http_api_synthesizes_named_inline_types(self) -> None:
        spec = {
            "openapi": "3.1.0",
            "info": {"title": "Test API", "version": "0.1.0"},
            "paths": {
                "/api/example": {
                    "get": {
                        "operationId": "getExample",
                        "responses": {
                            "200": {
                                "description": "Example response.",
                                "content": {
                                    "application/json": {
                                        "schema": {
                                            "type": "object",
                                            "properties": {
                                                "items": {
                                                    "type": "array",
                                                    "items": {
                                                        "type": "object",
                                                        "properties": {
                                                            "name": {"type": "string"},
                                                            "config": {
                                                                "type": "object",
                                                                "properties": {
                                                                    "enabled": {"type": "boolean"}
                                                                },
                                                                "required": ["enabled"],
                                                            },
                                                        },
                                                        "required": ["name", "config"],
                                                    },
                                                }
                                            },
                                            "required": ["items"],
                                        }
                                    }
                                },
                            }
                        },
                    },
                    "post": {
                        "operationId": "setExample",
                        "requestBody": {
                            "required": True,
                            "content": {
                                "application/json": {
                                    "schema": {
                                        "type": "object",
                                        "properties": {
                                            "mode": {"type": "string"},
                                            "selection": {
                                                "anyOf": [
                                                    {
                                                        "type": "object",
                                                        "properties": {"ref": {"type": "string"}},
                                                        "required": ["ref"],
                                                    },
                                                    {
                                                        "type": "object",
                                                        "properties": {"expr": {"type": "string"}},
                                                        "required": ["expr"],
                                                    },
                                                ]
                                            },
                                        },
                                        "required": ["mode", "selection"],
                                    }
                                }
                            },
                        },
                        "responses": {
                            "200": {
                                "description": "Stored.",
                                "content": {"application/json": {"schema": {"type": "string"}}},
                            }
                        },
                    },
                }
            },
            "components": {},
        }

        generate_web_http_api(self.repo_root, spec=spec)

        generated_client = (self.repo_root / "web" / "src" / "api" / "generated-client.ts").read_text(
            encoding="utf-8"
        )

        self.assertIn("getExample: defineOperation(", generated_client)
        self.assertIn("setExample: defineOperation(", generated_client)
        self.assertIn("export interface GetExampleResponse {", generated_client)
        self.assertIn("items: Array<GetExampleResponseItemsItem>;", generated_client)
        self.assertIn("export interface GetExampleResponseItemsItem {", generated_client)
        self.assertIn("config: GetExampleResponseItemsItemConfig;", generated_client)
        self.assertIn("export interface GetExampleResponseItemsItemConfig {", generated_client)
        self.assertIn("export interface SetExampleRequest {", generated_client)
        self.assertIn("selection: (SetExampleRequestSelectionOption1|SetExampleRequestSelectionOption2);", generated_client)
        self.assertIn("export interface SetExampleRequestSelectionOption1 {", generated_client)
        self.assertIn("export interface SetExampleRequestSelectionOption2 {", generated_client)
        self.assertNotIn("export type GetExampleResponse = object;", generated_client)
        self.assertNotIn("Array<object>", generated_client)

    def test_generate_web_http_api_expands_ref_backed_request_body_fields_and_removes_stale_spec(self) -> None:
        stale_spec_path = self.repo_root / "web" / "build-generated" / "http-openapi.json"
        write_json(stale_spec_path, {"stale": True})

        spec = {
            "openapi": "3.1.0",
            "info": {"title": "Test API", "version": "0.1.0"},
            "paths": {
                "/api/items/{itemId}": {
                    "post": {
                        "operationId": "updateItem",
                        "parameters": [
                            {
                                "name": "itemId",
                                "in": "path",
                                "required": True,
                                "schema": {"type": "string"},
                            }
                        ],
                        "requestBody": {
                            "required": True,
                            "content": {
                                "application/json": {
                                    "schema": {"$ref": "#/components/schemas/UpdateItemRequest"}
                                }
                            },
                        },
                        "responses": {
                            "200": {
                                "description": "Updated.",
                                "content": {"application/json": {"schema": {"type": "string"}}},
                            }
                        },
                    }
                }
            },
            "components": {
                "schemas": {
                    "UpdateItemRequest": {
                        "type": "object",
                        "properties": {
                            "enabled": {"type": "boolean"},
                            "label": {"type": "string"},
                        },
                        "required": ["enabled"],
                    }
                }
            },
        }

        generate_web_http_api(self.repo_root, spec=spec)

        generated_client = (self.repo_root / "web" / "src" / "api" / "generated-client.ts").read_text(
            encoding="utf-8"
        )

        self.assertIn("updateItem: defineOperation(", generated_client)
        self.assertIn('defineOperationParameter("path", "itemId")', generated_client)
        self.assertIn('["enabled", "label"]', generated_client)
        self.assertFalse(stale_spec_path.exists())


if __name__ == "__main__":
    unittest.main()