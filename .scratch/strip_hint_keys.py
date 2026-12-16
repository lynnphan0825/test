import json

for name in ["en.json", "vi.json", "zh.json"]:
    path = "app/i18n/" + name
    raw = open(path, "rb").read()
    crlf = b"\r\n" in raw
    data = json.loads(raw.decode("utf-8"))
    for key in ["bounded.hint_coords", "bounded.hint_reserved"]:
        data.pop(key, None)
    out = json.dumps(data, ensure_ascii=False, indent=2) + "\n"
    if crlf:
        out = out.replace("\n", "\r\n")
    open(path, "wb").write(out.encode("utf-8"))
    print(name, len(data), "crlf=", crlf)
