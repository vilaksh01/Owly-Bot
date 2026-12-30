# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""Asking this computer where it is."""

import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

from owly_bridge.system import OS_NAME, output


def parse_here(text):
    """Latitude and longitude from what a computer's own location tool prints, or None."""
    numbers = re.findall(r"(-?\d{1,3}\.\d+)", text)
    if len(numbers) < 2:
        return None
    lat, lon = float(numbers[0]), float(numbers[1])
    return (lat, lon) if abs(lat) <= 90 and abs(lon) <= 180 and (lat or lon) else None


# The Mac's own Location Services, asked by a small program built once from this text (needs the
# Xcode command line tools, which `xcode-select --install` gives). The first run asks you to allow it.
WHERE_SWIFT = """import CoreLocation
import Foundation
final class Ask: NSObject, CLLocationManagerDelegate {
  let manager = CLLocationManager()
  override init() { super.init(); manager.delegate = self; manager.desiredAccuracy = kCLLocationAccuracyHundredMeters }
  func decide() {
    switch manager.authorizationStatus {
    case .notDetermined: manager.requestWhenInUseAuthorization()
    case .denied, .restricted:
      FileHandle.standardError.write(Data("denied\\n".utf8))
      exit(2)
    default: manager.requestLocation()
    }
  }
  func locationManagerDidChangeAuthorization(_ m: CLLocationManager) { decide() }
  func locationManager(_ m: CLLocationManager, didUpdateLocations l: [CLLocation]) {
    guard let c = l.last else { return }
    print("\\(c.coordinate.latitude) \\(c.coordinate.longitude) \\(Int(c.horizontalAccuracy))")
    exit(0)
  }
  func locationManager(_ m: CLLocationManager, didFailWithError e: Error) {
    let code = (e as NSError).code
    if code == 0 { return }  // no position yet: it tries again
    FileHandle.standardError.write(Data("error \\(code)\\n".utf8))
    exit(code == 1 ? 2 : 1)
  }
}
let ask = Ask()
RunLoop.main.run()
"""
WHERE_PLIST = """<?xml version="1.0" encoding="UTF-8"?>
<plist version="1.0"><dict>
<key>CFBundleIdentifier</key><string>local.owly.where</string>
<key>NSLocationUsageDescription</key><string>Owly shows the weather where this computer is.</string>
<key>NSLocationWhenInUseUsageDescription</key><string>Owly shows the weather where this computer is.</string>
</dict></plist>
"""
WHERE_TOOL = Path.home() / ".owly" / "owly-where"


def mac_where(build=False):
    """The location helper's path, building it first when asked and when there is a compiler."""
    if WHERE_TOOL.exists():
        return str(WHERE_TOOL)
    swiftc = shutil.which("swiftc") or output(["xcrun", "--find", "swiftc"])
    if not build or not swiftc:
        return None
    import tempfile

    print("Building a small location helper (once)...", file=sys.stderr)
    with tempfile.TemporaryDirectory() as folder:
        (Path(folder) / "where.swift").write_text(WHERE_SWIFT)
        (Path(folder) / "Info.plist").write_text(WHERE_PLIST)
        WHERE_TOOL.parent.mkdir(parents=True, exist_ok=True)
        done = subprocess.run(
            [
                swiftc,
                "-O",
                str(Path(folder) / "where.swift"),
                "-o",
                str(WHERE_TOOL),
                "-Xlinker",
                "-sectcreate",
                "-Xlinker",
                "__TEXT",
                "-Xlinker",
                "__info_plist",
                "-Xlinker",
                str(Path(folder) / "Info.plist"),
            ],
            capture_output=True,
            text=True,
            timeout=240,
            check=False,
        )
    if done.returncode:
        try:
            WHERE_TOOL.unlink()
        except OSError:
            pass
        print("Could not build it:", done.stderr.strip()[-300:], file=sys.stderr)
        return None
    return str(WHERE_TOOL)


def where_am_i(build=False):
    """This computer's own idea of where it is, as ((lat, lon), hint). It asks the system, never a website."""
    command, hint = None, ""
    if OS_NAME == "mac":
        tool = shutil.which("CoreLocationCLI")
        if tool:
            command = [tool, "-once", "-format", "%latitude %longitude"]
        elif mac_where(build):
            command = [mac_where()]
        hint = (
            "Run ~/.owly/owly-where once in Terminal and choose Allow, or turn it on in System Settings > "
            "Privacy & Security > Location Services. Without the Xcode command line tools "
            "(xcode-select --install), say a city instead."
        )
    elif OS_NAME == "windows":
        script = (
            "Add-Type -AssemblyName System.Device;$w=New-Object System.Device.Location.GeoCoordinateWatcher;"
            "$w.Start();$t=0;while($w.Status -ne 'Ready' -and $t -lt 20){Start-Sleep -Milliseconds 500;$t++};"
            "$c=$w.Position.Location;'{0} {1}' -f $c.Latitude,$c.Longitude"
        )
        command = ["powershell", "-NoProfile", "-Command", script]
        hint = "Turn Location on in Windows settings, or say a city."
    else:
        tool = shutil.which("where-am-i") or next(
            (
                p
                for p in ("/usr/libexec/geoclue-2.0/demos/where-am-i", "/usr/lib/geoclue-2.0/demos/where-am-i")
                if os.path.exists(p)
            ),
            None,
        )
        command = [tool, "-t", "10"] if tool else None
        hint = "Install geoclue (its where-am-i), or say a city."
    if not command:
        return None, hint
    return parse_here(output(command, timeout=60) or ""), hint
