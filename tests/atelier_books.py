"""Small synthetic SD cards. Paths are stable across launches of one trial."""
import json
from pathlib import Path
import shutil
from zipfile import ZipFile

from story import story, create_epub, make_chapter

TRAIN = "Coast/Train.epub"
RIVER = "Hills/River.epub"
IMAGES = "Hills/Images.epub"
LONG_TITLE = "Żółty żagiel i źródło światła nad rzeką o zmierzchu " * 2


def books(card, current=None, empty=False):
    if empty:
        return
    for folder in ("Coast", "Hills"):
        (card / folder).mkdir()
    story(card / TRAIN)
    with ZipFile(card / TRAIN) as archive:
        chapters = [(title, archive.read(f"OEBPS/chapter{i}.xhtml").decode())
                    for i,title in enumerate(["The night train", "Three flashes"])]
    ending = ("Dawn", make_chapter("Dawn", "<p>Morning came.</p>"))
    create_epub(card / TRAIN, "The night train", [*chapters, ending])
    create_epub(card / RIVER, LONG_TITLE, [
        ("Bridge", make_chapter("Bridge", "<p>Silver willows leaned across the river.</p>").replace("<h1>Bridge</h1>", "")),
        ("Meadow", make_chapter("Meadow", "<p>Orchids grew in the meadow.</p>")), ending])
    create_epub(card / "Coast/Unknown.epub", "", [("", make_chapter("", "<p>Amber</p>"))])
    shutil.copyfile(Path("test/epubs/test_mixed_images.epub"), card / IMAGES)
    if current:
        entry = dict(path="/" + current, title={TRAIN: "The night train", RIVER: LONG_TITLE}.get(current, current),
                     author="CrossPoint Test Generator", coverBmpPath="")
        (card / ".crosspoint/recent.json").write_text(json.dumps(dict(books=[entry])))
