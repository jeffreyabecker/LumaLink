from __future__ import annotations

import sys
import unittest
from pathlib import Path
from unittest.mock import patch


TOOLS_ROOT = Path(__file__).resolve().parents[1]
if str(TOOLS_ROOT) not in sys.path:
    sys.path.insert(0, str(TOOLS_ROOT))

import run_web_vite


class RunWebViteTests(unittest.TestCase):
    def test_resolve_npx_command_prefers_windows_cmd_launcher(self) -> None:
        with patch.object(run_web_vite.platform, "system", return_value="Windows"):
            with patch.object(run_web_vite.shutil, "which", side_effect=[r"C:\nvm4w\nodejs\npx.cmd", None, None]):
                self.assertEqual([r"C:\nvm4w\nodejs\npx.cmd"], run_web_vite._resolve_npx_command())

    def test_main_uses_generated_selection_manifest_for_native_app_build(self) -> None:
        events: list[str] = []
        expected_manifest = (
            Path(run_web_vite.__file__).resolve().parents[1]
            / ".out"
            / "build"
            / "windows-msvc-debug"
            / "generated"
            / "native_app"
            / "module"
            / "module-selection.generated.json"
        )

        with patch.object(sys, "argv", ["run_web_vite.py", "build", "--target", "native_app"]):
            with patch.object(run_web_vite, "_run_cmake_configure", side_effect=lambda *args, **kwargs: events.append("configure")):
                with patch.object(run_web_vite, "_run_cmake_build_alias_target", side_effect=lambda *args, **kwargs: events.append("aliases")):
                    with patch.object(run_web_vite, "has_selected_module", return_value=("native_app", True)) as has_selected_module:
                        with patch.object(run_web_vite, "_run_vite", side_effect=lambda *args, **kwargs: events.append("vite")):
                            run_web_vite.main()

        self.assertEqual(["configure", "aliases", "vite"], events)
        has_selected_module.assert_called_once()
        self.assertEqual(expected_manifest, has_selected_module.call_args.kwargs["selection_manifest_path"])


if __name__ == "__main__":
    unittest.main()