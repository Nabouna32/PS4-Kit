"""Parcours kit-test avec faux outils ; aucune construction PKG ou console."""
import json
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

KIT = Path(__file__).resolve().parents[1]


class KitTestLogs(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name).resolve()
        tools = self.root / "tools"
        tools.mkdir()
        (tools / "cmake").write_text("""#!/bin/bash
if [[ $1 == --build ]]; then
  echo 'compile fixture'
  if [[ ${FAIL_BUILD:-} == 1 ]]; then exit 7; fi
  mkdir -p "$2/kit_test_eboot"
  printf fixture > "$2/kit_test_eboot/eboot.bin"
else
  echo 'configure fixture'
fi
""")
        (tools / "bash").write_text("""#!/bin/bash
if [[ $1 == scripts/make-pkg.sh ]]; then
  echo 'packaging fixture (pas de PKG)'
else
  exec /bin/bash "$@"
fi
""")
        for path in tools.iterdir():
            path.chmod(0o755)
        self.env = dict(os.environ, PATH=str(tools)+os.pathsep+os.environ["PATH"], SDK="/fixture-sdk")
        for name in ("PS4_KIT_DISK_GUARD", "PS4_KIT_DISK_FD"):
            self.env.pop(name, None)

    def test_build_propagates_status_and_logs_all_three_steps(self):
        build = self.root / "build"
        command = ["/bin/bash", KIT / "samples/kit-test/build.sh", "Debug", build]
        result = subprocess.run(command, cwd=KIT, env=self.env, capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stderr)
        for job, text in (("configure", "configure fixture"), ("build", "compile fixture"),
                          ("kit-test", "packaging fixture")):
            self.assertIn(text, (build / (job+".log")).read_text())
            self.assertEqual(json.loads((build / ("."+job+"-log.json")).read_text())["status"], "success")
        result = subprocess.run(command, cwd=KIT, env=dict(self.env, FAIL_BUILD="1"),
                                capture_output=True, text=True)
        self.assertEqual(result.returncode, 7, result.stderr)
        self.assertEqual(json.loads((build/".build-log.json").read_text())["status"], "failure")
        self.assertIn("compile fixture", (build/"build.log").read_text())


if __name__ == "__main__":
    unittest.main()
