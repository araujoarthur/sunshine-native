"""Exercise the original 0.30.0 phone RPCs in the upstream Luau simulator."""
from pathlib import Path
import importlib.util
import subprocess
import json
import sys

def generate(root, luau, out):
    sim = root / "tests/sim/run.py"
    spec = importlib.util.spec_from_file_location("rgvi_sim", sim)
    rg = importlib.util.module_from_spec(spec)
    # Upstream calls main() unconditionally, use only its bundling helpers.
    helpers, end, _ = sim.read_text("utf8").rpartition("\nmain()")
    assert end
    exec(compile(helpers, str(sim), "exec"), vars(rg))
    src = rg.sources(None)
    assert 'version = "0.30.0"' in src['real_garages_data']
    path = out / "world.luau"
    rg.bundle(src, 6, 0, path)
    s = path.read_text("utf8").split("\nstart()\ninit_models()")[0]
    hook = "local function from_script(name: string, p: any)"
    assert s.count(hook) == 1
    s = s.replace(hook, "local wireJson\n" + hook + '''
    if name == "rgvi_phone.reply" or (name == "rgvi_phone.to_page" and p.name == "ssr.cars") then
        print("WIRE " .. name .. " " .. wireJson(p))
    end
    if name:sub(1,5) == "rgvi." then return end
''')
    path.write_text(s + '''
start()
init_models()
wireJson = scripts[1].req("real_garages_core").json
N["VISE::_BANK_DEBIT"] = function(n) if world.bank < n then return 0 end; world.bank -= n; return n end
save.gen = 1
wait(60)
local Live = scripts[1].req("real_garages_live")
assert(Live.state and not Live.options.free)
local function ask(id, fn, arg)
    emit("rgvi_phone.call", { id = id, app = "sunshine", fn = "ssr." .. fn, args = {arg} })
    wait(4)
end
local before = world.bank
ask(1, "status")
ask(2, "form_llc")
assert(Live.state.llc and world.bank == before - Data.llc_fee)
ask(3, "buy_lot", Data.lots[1].id)
assert(Live.state.lots[Data.lots[1].id] and world.bank == before - Data.llc_fee - Data.lots[1].price)
bring("tempesta", 1, 1)
ask(4, "status")
ask(5, "register")
assert(#Live.state.cars == 1)
ask(6, "register")
assert(#Live.state.cars == 1)
assert(not next(errors))
''', encoding="utf8")
    result = subprocess.run([luau, path], capture_output=True, encoding="utf8", errors="replace")
    if result.returncode:
        print(result.stderr[:700], result.stdout[-450:])
        result.check_returncode()
    n = 0
    for line in result.stdout.splitlines():
        if not line.startswith("WIRE "):
            continue
        _, name, text = line.split(" ", 2)
        v = json.loads(text)
        path = out / f"event-{n}.json"
        path.write_text(text, encoding="utf8")
        print(n, name, v.get('id'), v.get('ok'), len(text))
        n += 1
    assert n == 11

if __name__ == "__main__":
    dst = Path("out").resolve()
    dst.mkdir(exist_ok=True)
    generate(Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve(), dst)
