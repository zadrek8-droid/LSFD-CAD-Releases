import argparse
import json
import re
from pathlib import Path

parser = argparse.ArgumentParser()
parser.add_argument("bank", type=Path)
args = parser.parse_args()
shared = Path(__file__).resolve().parents[1] / "shared/radio"
load = lambda name: json.loads((shared / name).read_text(encoding="utf-8"))
speech = load("speech.json")
rules = {r["audio"]: r for r in load("radio_recognition.json")["rules"] if "audio" in r}
manifest = json.loads((args.bank / "voice_manifest.json").read_text(encoding="utf-8-sig"))
clips = {}
for clip in manifest["files"]:
    if not (args.bank / clip).is_file():
        raise SystemExit(f"Missing catalog resource: {clip}")
    match = re.fullmatch(r"Voices/(am_onyx|am_eric|am_liam)/(.+)_([0-9]+)\.mp3", clip)
    if match:
        voice, key, _ = match.groups()
        clips.setdefault(key, {}).setdefault(voice, []).append(clip)
intents = {}
for key, variants in sorted(clips.items()):
    if not key.startswith("Fragments/"):
        continue
    intent = key.split("/")[1]
    if intent.startswith("id_"):
        continue
    rule = rules.get(intent, {})
    examples = speech["general"].get(intent, speech["tactical"].get(intent, []))
    meaning = examples[0] if examples else intent.replace("_", " ")
    assertion = ("requested" if intent.startswith("request_") else
                 "question" if intent.startswith(("do_you_copy", "confirm", "radio_check", "status_check")) else
                 "ordered" if intent.startswith(("go_ahead", "hold_", "resume_", "cancel_response")) else "confirmed")
    intents[intent] = dict(meaning=meaning, assertion=assertion,
                           category=rule.get("category", "radio"), examples=examples,
                           incompatible=["hypothetical", "quoted", "ambiguous", "negated"],
                           channels=[1, 2, 3, 4] * ("am_onyx" in variants) +
                                    [5, 6, 7] * bool({"am_eric", "am_liam"} & variants.keys()),
                           clip=key)
result = dict(identifiers=speech["identifiers"], intents=intents, clips=clips,
              otherAssets=[x for x in manifest["files"] if not x.startswith("Voices/")])
(shared / "iri_catalog.json").write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
print(f"{len(manifest['files'])} assets, {len(intents)} composable intents")
