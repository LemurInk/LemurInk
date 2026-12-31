"""Original PocketInk short story, distributed under the root MIT license."""
from generate_supsub_test_epub import create_epub, make_chapter


def story(path):
    chapters = [
        ("The night train", """<p>The last train left the city at eleven. By the time it reached the coast, the windows held only reflections.</p>
<p>Mara turned a page. Across the aisle, a small boy was drawing the sea from memory. Each wave began where the last one ended.</p>
<p>He looked up when the wheels went quiet.</p>
<p>“How far is it to the lighthouse?”</p>
<p>She closed her book over one finger and looked out into the dark.</p>"""),
        ("Three flashes", """<p>First a line of silver on the glass. Then a white house on the edge of a field, its garden wall bright as chalk.</p>
<p>“There,” she said.</p><p>The boy put down his pencil. The light came around once more, and for a moment every wave on his page was moving.</p>""")]
    create_epub(path, "The night train", [(t, make_chapter(t, body)) for t, body in chapters])
