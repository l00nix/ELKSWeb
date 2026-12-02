"""Exercise the real shell helper with isolated config and ktcp stand-ins."""
import json
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


class WebnetTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.root = Path(self.tmp.name)
        self.cfg = self.root / "net.cfg"
        self.calls = self.root / "calls.json"
        self.hooks = self.root / "hooks"
        self.ktcp = self.root / "ktcp"
        self.ktcp.write_text(
            "#!/usr/bin/env python3\nimport sys,json,os\n"
            "from pathlib import Path\n"
            "Path(os.environ['CALLS']).write_text(json.dumps(sys.argv[1:]))\n"
            "sys.exit(int(os.environ.get('KEXIT','0')))\n"
        )
        self.ktcp.chmod(0o755)
        self.script = self.root / "webnet"
        self.script.write_text(
            (ROOT / "share/webnet").read_text()
            .replace("/etc/net.cfg", str(self.cfg))
            .replace("/bin/ktcp", str(self.ktcp))
        )
        self.configure()

    def configure(self, extra=""):
        self.cfg.write_text(
            "link=ne0\nbaud=38400\ndevice=/dev/ttyS0\n"
            "localip=$LOCALIP\ngateway=$GATEWAY\nnetmask=$NETMASK\nmtu=\n"
            f"netstart='telnetd ftpd'\n"
            f"custom_prestart_network() {{ echo pre >> '{self.hooks}'; }}\n"
            f"custom_poststart_network() {{ echo post >> '{self.hooks}'; }}\n"
            + extra
        )

    def run_helper(self, *args, env=None):
        original = self.cfg.read_bytes() if self.cfg.exists() else None
        e = dict(os.environ, CALLS=str(self.calls))
        for key in ("LOCALIP", "GATEWAY", "NETMASK", "KEXIT"):
            e.pop(key, None)
        e.update(env or {})
        r = subprocess.run(["sh", str(self.script), *args], env=e,
                           text=True, capture_output=True)
        self.assertFalse(self.hooks.exists(), "network hooks must not run")
        if original is not None:
            self.assertEqual(self.cfg.read_bytes(), original)
        return r

    def argv(self):
        return json.loads(self.calls.read_text())

    def test_dhcp_uses_configured_link(self):
        self.assertEqual(self.run_helper().returncode, 0)
        self.assertEqual(self.argv(), ["-b", "-p", "ne0"])

    def test_static_address_and_mtu(self):
        self.configure('mtu="-m 1000"\n')
        r = self.run_helper("wd0", env={"LOCALIP": "10.0.0.66",
                            "GATEWAY": "10.0.0.1", "NETMASK": "255.255.255.0"})
        self.assertEqual(r.returncode, 0)
        self.assertEqual(self.argv(), ["-b", "-p", "wd0", "-m", "1000",
                                      "10.0.0.66", "10.0.0.1", "255.255.255.0"])

    def test_config_can_override_environment(self):
        self.configure("localip=192.168.1.5\n")
        self.assertEqual(self.run_helper(env={"LOCALIP": "10.0.0.66"}).returncode, 0)
        self.assertEqual(self.argv()[-1], "192.168.1.5")

    def test_slip_defaults(self):
        self.configure("link=slip\n")
        self.assertEqual(self.run_helper().returncode, 0)
        self.assertEqual(self.argv(), ["-b", "-p", "slip", "-s", "38400",
                                      "-l", "/dev/ttyS0"])

    def test_cslip_overrides(self):
        self.assertEqual(self.run_helper("cslip", "19200", "/dev/ttyS1").returncode, 0)
        self.assertEqual(self.argv(), ["-b", "-p", "cslip", "-s", "19200",
                                      "-l", "/dev/ttyS1"])

    def test_failure_propagates_without_retry(self):
        self.assertEqual(self.run_helper(env={"KEXIT": "5"}).returncode, 5)
        self.assertEqual(self.argv(), ["-b", "-p", "ne0"])

    def test_missing_configuration(self):
        self.cfg.unlink()
        self.assertEqual(self.run_helper().returncode, 1)
        self.assertFalse(self.calls.exists())

    def test_help_version_without_configuration(self):
        self.cfg.unlink()
        self.assertEqual(self.run_helper("--help").returncode, 0)
        self.assertEqual(self.run_helper("--version").stdout.strip(), "webnet 0.7.5dev2")
        self.assertFalse(self.calls.exists())

    def test_bad_arguments_do_not_start_network(self):
        for args in [("ne0", "19200"), ("ne0", "a", "b", "c")]:
            with self.subTest(args=args):
                self.assertEqual(self.run_helper(*args).returncode, 2)
                self.assertFalse(self.calls.exists())

    def test_missing_link_or_serial_settings(self):
        for config in ["link=\n", "link=slip\nbaud=\n", "link=cslip\ndevice=\n"]:
            with self.subTest(config=config):
                self.configure(config)
                self.assertEqual(self.run_helper().returncode, 2)
                self.assertFalse(self.calls.exists())


if __name__ == "__main__":
    unittest.main()
