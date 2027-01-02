"""Exercise the actual SDL input path with isolated cards and saved screen evidence."""
import hashlib
import json
import os
import re
from pathlib import Path
import subprocess
import sys
import tempfile

from PIL import Image
from atelier_books import books, TRAIN, RIVER, IMAGES
from pocket import DEVICES, prepare

out = Path(".artifacts/ui").resolve()
out.mkdir(parents=True, exist_ok=True)


def run(key, name, actions, expected, shots, *, setup=prepare, language="EN", orientation=0,
        launches=(), routes=(), absent=False, **extra):
    d = DEVICES[key]
    exe = Path(".pio/build", d["sim"], "program").resolve()
    folder = out / key / language / name
    folder.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as work:
        card = Path(work) / "fs_"
        cache = card / ".crosspoint"
        cache.mkdir(parents=True)
        if language != "EN" or orientation:
            (cache / "settings.json").write_text(json.dumps(dict(language=language, orientation=orientation)))
        setup(card)
        if absent:
            (card / "blocked").touch()
        answers = Path(work)/"routes.json"
        answers.write_text(json.dumps(dict(unmatched="fail",routes=routes)))
        (folder/"http.jsonl").write_text("")
        env = dict(os.environ, CROSSPOINT_SIM_HTTP_ROUTES=str(answers),
                   CROSSPOINT_SIM_HTTP_LOG=str(folder/"http.jsonl"), SDL_VIDEODRIVER="dummy", CROSSPOINT_SIM_SCREEN_TEXT="1",
                   CROSSPOINT_SIM_SD=str(card / "blocked/card" if absent else card), CROSSPOINT_SIM_INPUT_SCRIPT=actions,
                   CROSSPOINT_SIM_WAIT_TIMEOUT_MS="5000", **extra)
        for i, script in enumerate((*launches, actions)):
            env["CROSSPOINT_SIM_INPUT_SCRIPT"] = script
            logfile = folder / ("serial.log" if i == len(launches) else f"setup-{i}.log")
            with logfile.open("w") as log:
                subprocess.run([exe], cwd=work, env=env, timeout=32, stdout=log,
                               stderr=subprocess.STDOUT, check=True)
        text = logfile.read_text()
        for word in (expected if absent else ["Starting Lemur.ink version", "SCREEN: " + ("Uruchamianie" if language == "PL" else "BOOTING") + " | ", *expected]):
            assert word in text, (folder, word)
        for activity in set(w for w in expected if w.startswith("Entering activity:")):
            assert text.count(activity+"\n") == expected.count(activity), (folder, activity)
        if name in ("ok","cancel","retry","pull","push"):
            assert (cache/"sync-receipt.json").exists()==(name in ("ok","pull","push"))
            assert "Fetching remote progress" in text
        if name == "weight":
            assert json.loads((cache / "settings.json").read_text())["textWeight"] == 2
        if name == "literata":
            assert json.loads((cache / "settings.json").read_text())["fontFamily"] == 3
        if name == "opds-add":
            assert "Add Server" in text.rsplit("SCREEN: ", 1)[-1]
            assert not (cache/"opds.json").exists() or not json.loads((cache/"opds.json").read_text())["servers"]
        if name in ("opds-cancel", "opds-remove"):
            servers = json.loads((cache/"opds.json").read_text())["servers"]
            assert [item["name"] for item in servers] == (["Coast", "Hills"] if name=="opds-cancel" else ["Hills"])
        if name=="agreement":
            assert json.loads((cache/"koreader.json").read_text())["syncOnSleep"]
        if name=="routes":
            version=text.split("Starting Lemur.ink version ",1)[1].splitlines()[0]
            settings=text.split("Entering activity: SettingsList",1)[1]
            root,firmware=settings.split("Entering activity: Firmware",1)
            assert version not in root
            assert version in firmware
        digests = []
        for shot in shots:
            im = Image.open(Path(work) / (shot + ".bmp")).convert("L")
            im.save(folder / (shot + ".png"))
            expected_size = tuple(d["resolution"][::1 if orientation % 2 else -1])
            assert im.size == expected_size, (shot, im.size, expected_size)
            assert im.getextrema() == (0, 255), shot
            if key == "eego" and name == "system" and shot == "rows":
                # System has six 72 px rows. The touch cursor must not shade the first one.
                for y in range(215, 575, 72):
                    dark = im.crop((30, y, 515, y+1)).histogram()[0]
                    assert 230 <= dark <= 245, (y, dark)
                assert im.crop((200, 154, 410, 208)).getextrema() == (255, 255)
                assert 100 < im.crop((480, 300, 525, 345)).histogram()[0] < 250
                assert im.crop((480, 370, 525, 414)).histogram()[0] > 550
            if key == "x4" and name == "focus" and shot == "settings":
                for x in (40, 136, 252, 348):
                    # Every physical key needs a legible label on a cleared background.
                    assert 30 < im.crop((x, 760, x + 92, 800)).histogram()[0] < 1840
            if key == "eego" and name == "focus" and shot == "start":
                # Read, Library and Settings have equal targets and gaps between their icons.
                for x in (108, 276, 444):
                    assert im.crop((x - 16, 676, x + 16, 708)).histogram()[0] > 100
                for x in (192, 360):
                    assert im.crop((x - 35, 665, x + 35, 710)).getextrema() == (255, 255)
                assert im.crop((325, 530, 526, 655)).histogram()[0] > 200
            if key == "eego" and name == "power" and shot == "sleep":
                # The large day number starts below the weekday label.
                assert im.crop((40, 180, 200, 190)).getextrema() == (255, 255)
            if key == "eego" and name in ("library", "routes") and shot != "display":
                # The striped tail sits below the header actions and above the tabs.
                if name == "library" or shot in ("root", "focus"):
                    assert im.crop((340, 115, 552, 182)).histogram()[0] > 50
                if name == "library":
                    assert im.crop((40, 330, 145, 400)).getextrema() == (255, 255)
                elif shot == "firmware":
                    assert im.crop((370, 140, 552, 210)).histogram()[0] > 50
                elif shot in ("root", "focus"):
                    for y in range(251, 652, 80):
                        assert im.crop((60, y, 490, y + 1)).histogram()[0] >= 200
            if name == "routes" and shot == "display" and key == "eego":
                # Display keeps the same inset status rule as the Settings landing page.
                assert im.crop((44, 56, 508, 57)).getextrema() == (0, 0)
                assert im.getpixel((0, 56)) == 255
            digests.append(hashlib.sha256(im.tobytes()).hexdigest())
        # Restart must reproduce the heavy page. Time in the status bar may advance.
        if name == "weight":
            assert len(set(digests[:-1])) == len(shots) - 1
        else:
            assert len(set(digests)) == len(shots)
        print(key, language, name, "PASS", *shots)
        return digests


def shared(key, language):
    touch = "Touch" in DEVICES[key]["capabilities"]
    action = "TAP:514,730" if touch else "ENTER"
    run(key, "focus", f"350:SHOT:start.bmp;500:UP;800:SHOT:focus.bmp;1050:{action};1550:SHOT:settings.bmp;1800:QUIT",
        ["Entering activity: Home", "Entering activity: SettingsList",
         "Settings" if language == "EN" else "Ustawienia", "The night train"],
        ["start", "focus", "settings"], setup=lambda card: books(card, TRAIN), language=language)
    run(key, "rotated", f"500:{'TAP:95,700' if touch else 'ENTER'};1400:SHOT:page.bmp;1600:QUIT",
        ["Entering activity: Home", "Entering activity: EpubReader", "Mara"], ["page"],
        setup=lambda card: books(card, TRAIN), language=language, orientation=1)
    if touch:
        for orientation in range(4):
            run(key, f"cover-open-{orientation}", "500:TAP:100,250;1400:SHOT:page.bmp;1600:QUIT",
                ["Entering activity: Home", "Entering activity: EpubReader", "Mara"], ["page"],
                setup=lambda card: books(card, TRAIN), language=language, orientation=orientation)


def reading(key, language):
    touch = "Touch" in DEVICES[key]["capabilities"]
    resume = "TAP:95,700" if touch else "ENTER"
    home = "HOME" if touch else "BACK"
    forward = "SWIPE:450,310,80,310,190" if touch else "DOWN"
    reverse = "SWIPE:80,310,450,310,190" if touch else "UP"
    pl = language == "PL"
    for book, first, second in [(TRAIN,"Mara","silver | on"), (RIVER,"willows","Orchids")]:
        setup = lambda card: books(card, book)
        name = Path(book).stem
        actions = f"450:{resume};1200:SHOT:first.bmp;1500:{forward};2200:SHOT:next.bmp;2500:{reverse};3200:{forward};4000:{home};4650:SHOT:home.bmp;"
        for i in range(5):
            actions += f"{5000+1400*i}:{resume};{5700+1400*i}:{home};"
        run(key, name, actions+"12500:QUIT",
            ["Entering activity: EpubReader"]*6 + ["Entering activity: Home"]*7 +
            [first, second, "100%", "Czytaj" if pl else "Read", "Rozdz." if pl else "Ch."],
            ["first","next","home"], setup=setup, language=language)
        log = (out/key/language/name/"serial.log").read_text()
        for visit in log.split("Entering activity: EpubReader")[2:]:
            assert second in visit.split("Exiting activity: EpubReader")[0], name
    run(key, "sleep-book", f"500:{resume};1100:{forward};1950:SLEEP;4500:UP;7000:QUIT",
        ["silver | on", "Teraz czytasz" if pl else "Now reading", "sleep.bmp", "wake.bmp"], ["sleep", "wake"],
        setup=lambda card: books(card, TRAIN), language=language,
        CROSSPOINT_SIM_SCREENSHOTS="0:sleep.bmp",
        CROSSPOINT_SIM_INPUT_SCRIPT_AFTER_WAKE="1000:SHOT:wake.bmp;1500:QUIT")
    assert "silver | on" in (out/key/language/"sleep-book/serial.log").read_text().split("Entering activity: EpubReader")[-1]
    with Image.open(out/key/language/"sleep-book/sleep.png") as image:
        bottom = image.convert("L").crop((0, image.height * 9 // 10, image.width, image.height))
        assert bottom.histogram()[0] > 50
        assert bottom.crop((0, 0, 2, bottom.height)).getextrema() == (255, 255)
        assert bottom.crop((bottom.width - 2, 0, bottom.width, bottom.height)).getextrema() == (255, 255)
        if key == "eego":
            assert image.convert("L").crop((180, 555, 390, 563)).getextrema() == (0, 255)
        header = Image.eval(image.convert("L").crop((0, 0, image.width, 120)), lambda p: 255 - p)
        bounds = header.getbbox()
        assert bounds and bounds[2] - bounds[0] >= 160
        assert abs((bounds[0] + bounds[2]) / 2 - image.width / 2) <= 2
    for case, current, expected in [("empty", None, "Dodaj" if pl else "Add books"),
                                    ("removed", "Gone.epub", "Brak" if pl else "Book missing")]:
        run(key, case, "600:SHOT:home.bmp;850:QUIT", [expected, "Biblioteka" if pl else "Library"],
            ["home"], setup=lambda card: books(card,current,empty=not current), language=language)
    run(key, "no-card", "600:SHOT:error.bmp;850:QUIT", ["Reinsert SD card"], ["error"], absent=True)


def library(key, language):
    pl = language == "PL"
    touch = key == "eego"
    enter = "450:TAP:270,700;" if touch else "350:DOWN;650:ENTER;"
    tabs = ("Ostatnie | Autorzy | Tytuły" if pl else "Recent | Authors | Titles")
    controls = ("1200:TAP:480,96;1600:TAP:265,219;2000:TAP:265,219;2400:TAP:430,219;2800:TAP:430,219;"
                "3400:TAP:45,82;" if touch else
                "1200:ENTER:1150;2550:ENTER;2900:ENTER:1150;4300:ENTER;4700:ENTER:1150;6200:BACK;")
    run(key, "library", enter+"1050:SHOT:shelf.bmp;"+controls+"6750:QUIT",
        ["Entering activity: Home"]*2+["Entering activity: Library",tabs,"Unknown.epub","Żółty","CROSSPOINT TEST GENERATOR",
        "Nie rozpoczęto" if pl else "Not started"],["shelf"],setup=lambda c:books(c,TRAIN),language=language)
    run(key, "empty-library", "400:"+("TAP:155,700" if touch else "ENTER")+";1100:SHOT:empty.bmp;1450:"+
        ("TAP:260,730" if touch else "ENTER")+";2100:QUIT",
        ["Entering activity: Library", "Entering activity: FileBrowser"],["empty"],
        setup=lambda c:books(c,empty=True),language=language)
    if key == "x4" and pl:
        def long_metadata(card):
            books(card, TRAIN)
            path = card / ".crosspoint/recent.json"
            recent = json.loads(path.read_text())
            recent["books"][0].update(title="Żółć" * 100, author="Nguyễn Łucja")
            path.write_text(json.dumps(recent))
        run(key, "long-metadata", enter + "1100:DOWN;1450:DOWN;1750:UP;2150:SHOT:long.bmp;2450:QUIT",
            ["Entering activity: Library", "NGUYỄN ŁUCJA", "ŻółćŻółć"], ["long"],
            setup=long_metadata, language=language)
        log = (out/key/language/"long-metadata/serial.log").read_text().split("Entering activity: Library")[-1]
        assert "…" in log and "�" not in log
    if touch:
        run(key,"search",enter+"1000:TAP:424,96;1550:TAP:252,537;1850:TAP:199,537;2200:TAP:465,720;"
            "2700:SHOT:result.bmp;3000:TAP:230,300;3800:HOME;4600:TAP:270,700;5300:QUIT",
            ["Entering activity: Library"]*2+["Entering activity: KeyboardEntry","Entering activity: EpubReader","Mara"],
            ["result"], setup=books, language=language)
        last=(out/key/language/"search/serial.log").read_text().split("Entering activity: Library")[-1]
        assert "“tr”" in last and "night train" in last, last[-300:]
        run(key,"miss",enter+"1000:TAP:424,96;1500:TAP:50,540;1800:TAP:50,540;2100:TAP:460,720;"
            "2600:SHOT:miss.bmp;3000:TAP:270,730;3550:TAP:105,92,1300;5450:QUIT",
            ["Wyczyść wyszukiwanie" if pl else "Clear search","Wczytywanie książek" if pl else "Reading your books"],
            ["miss"],setup=books,language=language)
        assert (out/key/language/"miss/serial.log").read_text().count("[LIB] reconciled:") >= 2


def control_center():
    # Drag past the track so the last held sample reaches minimum brightness.
    run("eego", "control-center",
        "450:TAP:250,29;850:SHOT:panel.bmp;1050:TAP:485,125;1350:TAP:65,221;1750:SHOT:active.bmp;"
        "2150:SWIPE:310,125,16,125,500;2850:TAP:452,221;3250:SHOT:ends.bmp;3550:TAP:90,290;"
        "3900:SHOT:off.bmp;4200:TAP:276,500;4650:QUIT",
        ["Entering activity: FrontlightPanel", "Jasność", "60%", "61%", "Barwa ciepła", "49%",
         "Exiting activity: FrontlightPanel"], ["panel", "active", "ends", "off"],
        setup=lambda card: books(card, RIVER), language="PL")
    folder = out / "eego/PL/control-center"
    for shot in ("panel", "active", "ends", "off"):
        with Image.open(folder / f"{shot}.png") as im:
            # Adjusting brightness turns on the lamp. The first shortcut turns it off.
            lamp = im.crop((82, 268, 98, 273))
            assert (lamp.getextrema() == (0, 0)) == (shot in ("active", "ends"))
            if shot == "ends":
                # Both thumb centers are white at 1% brightness and 100% warmth.
                for x, y in ((103, 124), (451, 220)):
                    assert im.getpixel((x, y)) == 255 and im.getpixel((x - 10, y)) == 0


def typography(key, language):
    touch = key == "eego"
    enter = ("400:TAP:95,700;950:TAP:280,390;1350:TAP:275,720;" if touch else
             "400:ENTER;950:ENTER;1350:UP;1750:ENTER;")
    back = "TAP:270,175" if touch else "BACK;3150:BACK"
    pl = language == "PL"
    images = "Obrazy EPUB" if pl else "EPUB images"
    spacing = "1,2×" if pl else "1.2×"
    run(key, "text", enter+"2350:SHOT:panel.bmp;2600:"+back+";3750:SHOT:page.bmp;4000:QUIT",
        ["Entering activity: TextSettings", images, "This | EPUB"],
        ["panel","page"], setup=lambda c:books(c,IMAGES), language=language)
    log = (out/key/language/"text/serial.log").read_text().split("Entering activity: TextSettings")[1]
    preview, page = log.split("Exiting activity: TextSettings")
    assert "This | EPUB" in preview and "This | EPUB" in page and images not in page
    assert "14 pt" in preview and spacing in preview and "5 px" in preview

    if touch:
        def legacy_noto(card):
            books(card, TRAIN)
            path = card / ".crosspoint/settings.json"
            settings = json.loads(path.read_text()) if path.exists() else {}
            settings["fontFamily"] = 1
            path.write_text(json.dumps(settings))

        adjust = ("400:TAP:95,700;950:SHOT:normal.bmp;1250:TAP:280,390;1650:TAP:275,720;"
                  "2250:SHOT:light.bmp;2550:TAP:276,650;3000:SHOT:medium.bmp;3350:TAP:452,650;"
                  "3850:SHOT:heavy.bmp;4200:TAP:270,175;4900:SHOT:changed.bmp;5200:HOME;6100:QUIT")
        run(key, "weight", "400:TAP:95,700;1200:SHOT:restart.bmp;1500:QUIT",
            ["Entering activity: EpubReader", "Mara"], ["normal","light","medium","heavy","changed","restart"],
            launches=[adjust], setup=lambda c:books(c,TRAIN), language=language)
        folder = out/key/language/"weight"
        def ink(name, bottom):
            with Image.open(folder/(name+".png")) as image:
                return image.crop((45,145,505,bottom)).histogram()[0]
        assert ink("light",275) < ink("medium",275) < ink("heavy",275)
        assert ink("normal",650) < ink("changed",650) == ink("restart",650)
        run(key, "literata", "400:TAP:95,700;1200:SHOT:restart.bmp;1600:TAP:280,390;2000:TAP:275,720;2800:QUIT",
            ["Entering activity: EpubReader", "Literata", "Mara"], ["family", "panel", "restart"],
            launches=[enter+"1950:TAP:450,350;2550:TAP:150,480;3050:SHOT:family.bmp;"
                      "3350:TAP:45,82;3950:SHOT:panel.bmp;4250:TAP:270,175;4950:HOME;5950:QUIT"],
            setup=legacy_noto, language=language)
        applied = ["16 pt", "1,6×" if pl else "1.6×", "20 px", "Ramki" if pl else "Placeholder"]
        # Drag from the outer half of the thumb at the minimum size.
        edits = (enter+"1700:TAP:107,434;2050:SWIPE:98,434,345,434,300;2650:TAP:390,506;3150:TAP:370,570;"
                 "3650:TAP:440,710;4150:SHOT:edits.bmp;4650:TAP:135,709;5200:SHOT:modes.bmp;"
                 "5650:TAP:277,383;6150:SHOT:placeholder.bmp;6600:SWIPE:270,200,270,550,180;7400:HOME;8250:QUIT")
        run(key,"type-restart",enter+"2600:TAP:430,365;3200:SHOT:tabs.bmp;"
            "3550:TAP:45,80;4150:TAP:70,365;4950:QUIT",
            [*applied, "This | EPUB", "Układ" if pl else "Layout"],
            ["edits","modes","placeholder","tabs"], launches=[edits],setup=lambda c:books(c,IMAGES),
            language=language)
        folder = out/key/language/"type-restart"
        visit = (folder/"serial.log").read_text().split("Entering activity: TextSettings")[1]
        assert visit.count(" | Układ | Styl | " if pl else " | Layout | Style | ") == 2
        saved = visit.split("SCREEN: ")[1].splitlines()[0]
        assert all(value in saved for value in applied)
        log = (folder/"setup-0.log").read_text()
        assert "12 pt" in log and ("Pomijaj" if pl else "Suppress") in log
        with Image.open(folder/"edits.png") as edited:
            # The right-hand Hide segment is filled after the tap.
            assert edited.getpixel((405, 690)) == 0
        assert "This | EPUB" in log.split("Exiting activity: TextSettings")[1]


def settings(key, language):
    touch = key == "eego"
    enter = "400:TAP:428,700;" if touch else "350:UP;650:ENTER;"
    back = "SWIPE:2,350,240,350,160" if touch else "BACK"
    actions = enter+"1150:SHOT:root.bmp;"
    t=1450
    for i in range(6):
        if not touch and i:
            actions+=f"{t}:DOWN;"
            t+=300
        action = f"TAP:180,{180 if i == 0 else 240+i*80}" if touch else "ENTER"
        actions+=f"{t}:{action};"
        if i == 0:
            actions+=f"{t+400}:SHOT:display.bmp;"
        actions+=f"{t+600}:{back};"
        t+=1200
    open_firmware = "TAP:180,720" if touch else "ENTER"
    actions+=f"{t}:SHOT:focus.bmp;{t+300}:DOWN;{t+600}:{open_firmware};{t+1400}:SHOT:firmware.bmp;{t+2100}:{back};{t+2900}:QUIT"
    run(key, "routes",actions,["Entering activity: SettingsList"]+["Entering activity: Settings"]*4+["Entering activity: SyncStatus","Entering activity: NetworkModeSelection",
        "Entering activity: Firmware", ("Łączność" if language=="PL" else "Connectivity")+" | Firmware", "Lemur.ink",
        "Importuj książki" if language=="PL" else "Import books", "System"],
        ["root","display","focus","firmware"],setup=lambda c:books(c,TRAIN),language=language)
    if touch and language == "PL":
        log = (out/key/language/"routes/serial.log").read_text()
        assert "Czcionka interfejsu" in log and "Przywróć podświetlenie" in log
        run(key, "system", enter+"950:TAP:180,560;1500:SHOT:rows.bmp;1900:DOWN;2350:SHOT:focus.bmp;"
            "2700:TAP:180,468;3200:SHOT:clock.bmp;3600:TAP:42,84;4150:QUIT",
            ["Język | Polski", "Rozszerzenia plików", "Strefa czasowa"],
            ["rows", "focus", "clock"], setup=lambda c:books(c,TRAIN), language=language)
        folder=out/key/language/"system"
        with Image.open(folder/"focus.png") as focused:
            assert focused.crop((350, 230, 450, 270)).histogram()[0] > 600
        assert "Język | Polski" in (folder/"serial.log").read_text().split("SCREEN:")[-1]


def opds_forms():
    def setup(card):
        books(card, TRAIN)
        (card/".crosspoint/opds.json").write_text(json.dumps(dict(servers=[
            dict(name=title,url=f"https://{title.lower()}.invalid/opds") for title in ("Coast","Hills")])))
    enter = "400:TAP:455,700;950:TAP:180,640;1450:TAP:180,324;"
    run("eego","opds-add",enter+"1950:SHOT:list.bmp;2250:TAP:260,700;2750:SHOT:editor.bmp;"
        "3100:TAP:280,700;3650:SHOT:url.bmp;3900:TAP:475,721;4700:QUIT",
        ["Entering activity: OpdsSettings","https://","Entering activity: KeyboardEntry"],
        ["list","editor","url"],setup=lambda c:books(c,TRAIN))
    for name,action in (("opds-cancel","TAP:270,406"),("opds-remove","TAP:270,470")):
        run("eego",name,enter+"1950:TAP:170,254;2450:TAP:104,700;2830:SHOT:confirm.bmp;"
            f"3050:{action};4150:SHOT:after.bmp;4400:QUIT",
            ["Entering activity: OpdsSettings","Entering activity: Confirmation","Coast"],
            ["confirm","after"],setup=setup)


def sync_card(card, current=TRAIN, smart=False):
    books(card,current)
    cache=card/".crosspoint"
    (cache/"koreader.json").write_text(json.dumps(dict(cfgVersion=3,username="reader",
        password="test-only",serverUrl="https://sync.invalid",serverType=1,syncBehavior=int(smart),
        syncClippings=False,sendMetadata=False)))
    (cache/"wifi.json").write_text(json.dumps(dict(lastConnectedSsid="Fixture",
        credentials=[dict(ssid="Fixture",password="test-only")])))


def sync(key,language):
    touch=key=="eego"
    enter=("400:TAP:428,700;950:TAP:175,400;" if touch else
           "400:UP;750:ENTER;1150:DOWN;1450:DOWN;1750:ENTER;")
    back="SWIPE:2,350,240,350,160" if touch else "BACK"
    for case,setup in [("setup",lambda c:books(c,TRAIN)),("unread",sync_card)]:
        run(key,case,enter+f"2400:SHOT:status.bmp;2800:{back};3500:QUIT",
            ["Entering activity: SyncStatus","Konto" if language=="PL" else "Sync account"],
            ["status"],setup=setup,language=language)
        assert not (out/key/language/case/"http.jsonl").read_text()
    if not touch or language!="EN":
        return
    local="400:TAP:95,700;1200:HOME;2100:QUIT"
    for case,status,smart,extra,n in [
        ("ok",404,True,"",3),("retry",500,False,"3800:TAP:260,715;",2),
        ("cancel",200,False,"3900:SWIPE:2,350,255,350,160;",1),
        ("pull",200,False,"3900:TAP:270,592;",1),("push",200,False,"3900:TAP:270,682;",2)]:
        routes=[dict(method="GET",url="https://sync.invalid/syncs/progress/*",status=status,
                     body=dict(progress="/body/DocFragment[2]/body/p[1]/text().0",percentage=0.65,device="fixture")),
                dict(method="PUT",url="https://sync.invalid/syncs/progress",status=200,body={})]
        run(key,case,enter+"1450:SHOT:status.bmp;1850:TAP:265,695;1990:TAP:265,695;2950:SHOT:result.bmp;"+
            extra+"6350:QUIT",["Entering activity: SyncStatus","Entering activity: KOReaderSync"],
            ["status","result"],launches=[local],routes=routes,setup=lambda c:sync_card(c,smart=smart),
            CROSSPOINT_SIM_WIFI_NETWORKS="Fixture:-40",CROSSPOINT_SIM_WIFI_CONNECT="success")
        folder=out/key/language/case
        requests=[r for r in (folder/"http.jsonl").read_text().splitlines() if "/syncs/progress" in r]
        assert len(requests)==n,requests
        log=(folder/"serial.log").read_text()
        assert {"retry":"Retry","cancel":"Apply remote progress"}.get(case,"Progress synced") in log
        if case in ("pull","push"):
            assert "Apply remote progress" in log and "Upload local progress" in log
        if case=="cancel":
            assert "Mara" in log.split("Cancelled")[-1]
        assert sum(json.loads(r)["method"]=="PUT" for r in requests)==(case in ("ok","push"))


def reflow_offset():
    from story import create_epub, make_chapter

    def setup(card):
        sync_card(card)
        text = "".join(f"<p>Marker{i:02} on the coast. A bird landed on the window and folded its wings after the rain.</p>"
                       for i in range(66))
        create_epub(card/TRAIN, "The night train", [("Harbour",make_chapter("Harbour",text)),
                    ("Return",make_chapter("Return","<p>Last stop.</p>"))])

    run("x4","reflow-offset","400:ENTER;1100:DOWN;1600:DOWN;2100:SHOT:before.bmp;2450:ENTER;2900:UP;3250:ENTER;"
        "3650:DOWN;3950:DOWN;4300:ENTER;4750:DOWN;5150:ENTER;5600:BACK;6000:UP;6350:UP;7050:ENTER;7550:SHOT:sync.bmp;"
        "7950:BACK;8600:SHOT:after.bmp;8850:BACK;9500:ENTER;10400:QUIT",
        ["Entering activity: EpubReader"]*2+["Entering activity: TextSettings","Entering activity: SyncStatus"],
        ["before","sync","after"],setup=setup)
    folder=out/"x4/EN/reflow-offset"
    assert not (folder/"http.jsonl").read_text()
    before, rest=(folder/"serial.log").read_text().split("Entering activity: TextSettings")
    reflow, after=rest.split("Entering activity: SyncStatus")
    anchor=re.findall(r"Marker[0-9]+",before.split("Entering activity: EpubReaderMenu")[0].split("SCREEN:")[-1])[0]
    assert anchor in reflow.split("Exiting activity: TextSettings")[-1]
    panels=[line for line in after.splitlines() if "SCREEN:" in line and "Ch. " in line]
    assert anchor in panels[-1] and "Progress" in panels[-2]
    assert panels[-2].split("Ch. ")[1].split(" | ")[0] == panels[-1].split("Ch. ")[1].split(" | ")[0]
    assert re.findall(r"([0-9]+)%",panels[-2])[-1] == re.findall(r"([0-9]+)%",panels[-1])[-1]


def agreement():
    run("eego","agreement","450:SHOT:home.bmp;700:TAP:275,730;1350:SHOT:shelf.bmp;1650:TAP:45,82;"
        "2250:TAP:428,700;2750:TAP:160,400;3300:SHOT:status.bmp;3600:TAP:205,560;4000:TAP:45,80;"
        "4550:TAP:45,80;5200:TAP:95,700;5900:SHOT:page.bmp;6250:QUIT",
        ["Entering activity: Home"]*3+["Entering activity: Library","Entering activity: SettingsList",
        "Entering activity: SyncStatus","Entering activity: EpubReader","Mara"],
        ["home","shelf","status","page"],launches=["400:TAP:95,700;1250:HOME;2150:QUIT"],setup=sync_card)
    folder=out/"eego/EN/agreement"
    assert not (folder/"http.jsonl").read_text()
    panels=[line for line in (folder/"serial.log").read_text().splitlines() if "SCREEN:" in line and "Ch. " in line]
    assert len(panels)>=3
    for part in ["Progress","Sync now","Mara"]:
        assert any(part in line for line in panels),part
    assert len({re.search(r"Ch[.] (\d+/\d+)",line)[1] for line in panels})==1
    shelf = next(line for line in (folder/"serial.log").read_text().splitlines() if "SCREEN:" in line and "Authors" in line)
    assert "Ch. " not in shelf and "The night train" in shelf
    assert len({re.findall(r"(\d+)%",line)[-1] for line in [*panels, shelf]})==1

    def remap(card):
        sync_card(card)
        (card/".crosspoint/settings.json").write_text(json.dumps(dict(frontButtonBack=1,frontButtonConfirm=0)))
    run("x4","reader-sync","400:BACK;1000:BACK;1500:UP;1850:UP;2200:UP;2550:BACK;3150:SHOT:sync.bmp;"
        "3550:ENTER;4300:QUIT",["Entering activity: SyncStatus","Sync now","Mara"],["sync"],setup=remap)
    assert not (out/"x4/EN/reader-sync/http.jsonl").read_text()

    # Reopen the menu directly from a size change. Sync must wait for the new page.
    run("x4","reflow","400:ENTER;950:ENTER;1350:UP;1750:ENTER;2150:DOWN;2450:DOWN;2800:ENTER;"
        "3250:DOWN;3650:ENTER;4100:BACK;4500:UP;4850:UP;5550:ENTER;5950:SHOT:sync.bmp;6250:ENTER;8400:QUIT",
        ["Entering activity: TextSettings", "16 pt", "Entering activity: SyncStatus", "Entering activity: KOReaderSync"],
        ["sync"], setup=sync_card, CROSSPOINT_SIM_WIFI_NETWORKS="Fixture:-40", CROSSPOINT_SIM_WIFI_CONNECT="success")
    log=(out/"x4/EN/reflow/serial.log").read_text()
    page, status=log.split("Entering activity: SyncStatus")
    assert "Mara" in page.split("Exiting activity: TextSettings")[-1]
    assert "Ch. 1/2" in page and "Ch. 1/2" in status
    assert "23%" in page and "23%" in status
    reflow_offset()
    for orientation in (1,2,3):
        run("x4",f"rot{orientation}","400:ENTER;950:ENTER;1350:UP;1750:ENTER;2300:SHOT:text.bmp;2600:BACK;"
            "3000:UP;3400:UP;4200:ENTER;4850:SHOT:status.bmp;5200:QUIT",
            ["Entering activity: TextSettings","Entering activity: SyncStatus","Sync now"],
            ["text","status"],setup=sync_card,orientation=orientation)
    run("x4","quick-more","400:ENTER:920;1500:BACK;1810:ENTER:930;2940:BACK;3400:ENTER;4400:QUIT",
        ["Entering activity: EpubReader","Browse Files","Mara"],[],setup=lambda c:books(c,TRAIN))
    assert (out/"x4/EN/quick-more/serial.log").read_text().count(" | More | The night | train | Progress") == 3
    run("x4","quick-select","400:DOWN;650:ENTER;1150:ENTER;1320:ENTER;1490:DOWN;1640:ENTER;2600:QUIT",
        ["Entering activity: Library","Entering activity: EpubReader","Mixed Format Tests"],[],
        setup=lambda c:books(c,TRAIN))


if __name__ == "__main__":
    if "--atelier" in sys.argv:
        control_center()
        for key in ("eego","x4"):
            for language in ("EN","PL"):
                for suite in (shared,library,typography,settings,sync):
                    suite(key,language)
        opds_forms()
        agreement()
        reading("eego","EN")
        reading("x4","PL")
        sys.exit(0)
    for key in sys.argv[1:] or ["eego"]:
        if key in ("eego", "x4"):
            for language in ("EN", "PL"):
                shared(key, language)
        touch = "Touch" in DEVICES[key]["capabilities"]
        action = "TAP:0.85,0.1;1050:TAP:0.35,0.45" if touch else "ENTER:950;2100:ENTER"
        run(key, "FileBrowser", f"400:SHOT:home.bmp;650:{action};2750:SHOT:files.bmp;3000:QUIT",
            ["SCREEN: BOOTING | ", "Entering activity: Home", "Entering activity: FileBrowser", "SD card", "Night Train"], ["home", "files"])
        if key != "eego":
            continue
        control_center()
        hashes = run(key, "read", "350:TAP:470,78;850:TAP:200,345;1350:TAP:200,274;2050:SHOT:first.bmp;"
                     "2300:SWIPE:450,310,80,310,190;3100:SHOT:second.bmp;3350:QUIT",
                     ["Entering activity: EpubReader", "Mara", "Three | flashes"], ["first", "second"])
        baseline = Path("tests/a4.sha256")
        if baseline.exists():
            assert hashes == baseline.read_text().split(), "Review .artifacts/ui/eego/EN/read before updating baseline"
        print("Page hashes", *hashes)
        run(key, "settings", "600:TAP:428,700;1100:SHOT:settings.bmp;1300:QUIT",
            ["Entering activity: SettingsList", "Import books"], ["settings"])
        run(key, "offline", "350:TAP:470,78;850:TAP:200,490;1400:TAP:200,511;2350:SHOT:home.bmp;2600:QUIT",
            ["Failed to start Access Point!"], ["home"], CROSSPOINT_SIM_WIFI_AP="fail")
        run(key, "power", "700:SLEEP;3400:UP;5400:QUIT",
            ["First book", "Press power to wake", "sleep.bmp", "wake.bmp"], ["sleep", "wake"],
            CROSSPOINT_SIM_SCREENSHOTS="0:sleep.bmp",
            CROSSPOINT_SIM_INPUT_SCRIPT_AFTER_WAKE="900:SHOT:wake.bmp;1300:QUIT")
