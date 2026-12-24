"""Write a portable inventory of the dependencies Meson actually resolved."""
import configparser
import json
import subprocess
import sys
from pathlib import Path


def inventory(build: Path) -> dict:
    info = build / "meson-info"

    def read(name):
        return json.loads((info / f"intro-{name}.json").read_text(encoding="utf-8"))

    project = read("projectinfo")
    wraps = {}
    for entry in project["subprojects"]:
        name = entry["name"]
        source = configparser.ConfigParser(interpolation=None)
        source.read(Path(__file__).resolve().parents[1] / "subprojects" / f"{name}.wrap")
        fields = source["wrap-file"]
        wraps[name] = {
            "version": entry["version"],
            "source": fields["source_url"],
            "sha256": fields["source_hash"],
            "patch_sha256": fields.get("patch_hash"),
        }

    return {
        "project": project["descriptive_name"],
        "version": project["version"],
        "meson": subprocess.check_output(["meson", "--version"], text=True).strip(),
        "ninja": subprocess.check_output(["ninja", "--version"], text=True).strip(),
        "dependencies": [
            {"name": dep["name"], "version": dep["version"]} for dep in read("dependencies")
        ],
        "subprojects": wraps,
    }


if __name__ == "__main__":
    directory = Path(sys.argv[1])
    output = directory / "dependency-inventory.json"
    output.write_text(json.dumps(inventory(directory), indent=2) + "\n", encoding="utf-8")
    print(output)
