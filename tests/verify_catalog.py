"""Cross-check the offline HTML, CSV, model list and simulated test inputs."""
from collections import Counter
from pathlib import Path
import csv
import json
import re

ROOT = Path(__file__).resolve().parent.parent
HERE = ROOT / "tests"
REF = ROOT / "reference" / "Kerosene-v0.14.0-alpha"

# hit mask -> description, category, manual task, PartnerDrive entry, speed profile
GROUPS = {
    "01": ("一般陆地", "0", 548, "482", "模式 2 / 3"),
    "02": ("固定翼类", "1", 551, "482", "模式 2 试用"),
    "04": ("轻型陆地", "2", 548, "482", "模式 2 / 3"),
    "08": ("旋翼类", "5", 552, "482", "模式 2 试用"),
    "10": ("摩托类", "7", 549, "482", "模式 2 / 3"),
    "30": ("自行车", "8", 549, "482", "模式 3 限速试用"),
    "40": ("水上", "9–11", 550, "543", "4 / 15 m/s"),
    "80": ("轨道类", "12–13", 553, "482", "模式 2 试用"),
}

def check(test, reason):
    if not test:
        raise ValueError(reason)


def load_items():
    src = (REF / "vehicles.txt").read_text(encoding="utf-8-sig").splitlines()
    names = dict(x.split("=", 1) for x in (REF / "vehicle-names.zh-CN.ini").read_text(
        encoding="utf-8-sig").splitlines() if x and not x.startswith("#"))
    items = []
    for i, raw in enumerate(src, 1):
        if not raw or raw.startswith("#"):
            continue
        cat, code, key, notes = raw.split("|")
        fields = dict(x.split("=", 1) for x in notes.split(";"))
        presets = fields.get("presets", "")
        label = fields.get("name") or fields.get("title") or code
        tag = "name.vehicle_variant." + code + "|" + presets if presets else "name.vehicle." + code
        items.append(dict(code=code, label=names.get(tag, label), english=label, cat=cat,
                          variant=bool(presets), line=i, override=key))
    return items


def verify():
    items = load_items()
    names = list(dict.fromkeys(x["code"] for x in items))
    check(len(items)==361 and len(names)==327 and sum(x["variant"] for x in items)==34, "variant count")
    check(sum(bool(x["override"]) for x in items)==25, "explicit key references")
    fixture = (HERE / "catalog_cases.hpp").read_text(encoding="utf-8")
    examples = re.findall(r"\{0x([0-9A-F]+)ULL,0x(\w+)u,(\d+)\}, // (\w+)",fixture)
    check([x[3] for x in examples]==names, "fixture order")
    check(len({x[0] for x in examples})==327, "unique model keys")
    masks = Counter(x[1] for x in examples)
    check(masks == {"01":233,"02":11,"04":3,"08":12,"10":20,"30":7,"40":32,"80":9}, "group counts")
    index={code:(key,mask,cls) for key,mask,cls,code in examples}
    page=(ROOT / "载具任务查询.html").read_text(encoding="utf-8")
    rows=json.loads(page.split('<script id="records" type="application/json">')[1].split("</script>")[0])
    with (ROOT / "载具任务清单.csv").open(encoding="utf-8-sig", newline="") as stream:
        records=list(csv.reader(stream))[1:]
    check(len(rows)==len(records)==len(items), "export count")
    check({x['code'] for x in rows if x["verified"]}=={"bmx","avarus","torlan","lowline"}, "driven set")
    check(sum(x["verified"] for x in rows)==4, "driven model count")
    for item,row,fields in zip(items,rows,records):
        code=item["code"]
        key,mask,cls=index[code]
        group,classes,manual,task,profile=GROUPS[mask]
        check(cls==classes.split("–")[0], code)
        check(not item["override"] or item["override"]=="0x"+key, code)
        item.update(key=key,mask=mask,group=group,cls=classes,manual=manual,task=task,profile=profile)
        check(all(row[k]==v for k,v in item.items()), "HTML "+code)
        check(not (row["variant"] and row["verified"]), "variant "+code)
        check(fields==[row["label"],code,"0x"+key,group,"类别 "+classes,str(manual),task,profile,
                       row["state"],row["note"],str(row["seats"]),row["cat"],row["english"],
                       "是" if row["variant"] else "否",str(row["line"])], "CSV "+code)
    print("PASS  361 list entries, 34 presets, 25 explicit key references, 327 mock inputs")
    print("PASS  All HTML and CSV entries agree with the fixtures, Kero names and group mapping")


if __name__ == "__main__":
    verify()
