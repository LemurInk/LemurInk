# Lemur.ink — referencje do wdrożenia w firmware

Zastąp dekoracyjne kropki Atelier cienkim, pręgowanym ogonem. W domyślnym trybie uśpienia pokaż śpiącego lemura z datą i kartą bieżącej książki. PNG przedstawiają makiety Penpota w rozdzielczości portretowej EEGOREAD A4 552 × 768. Tytuły, datę, wersję i postęp rysuj z danych urządzenia.

## Ekrany

| Referencja | Co przenieść do firmware |
| --- | --- |
| [Start](01-start.png) | Jeden ogon przy prawej krawędzi nad dolną nawigacją. Prosta okładka zastępcza z tytułem. |
| [Pusta biblioteka](02-pusta-biblioteka.png) | Ogon w dolnym narożniku nad przyciskiem przeglądania plików. |
| [Biblioteka](03-biblioteka.png) | Mały ogon w nagłówku, pod ikonami i nad zakładkami. Proste okładki zastępcze bez dekoracji. |
| [Brak wyników](04-brak-wynikow.png) | Dolny narożnik nad przyciskiem czyszczenia wyszukiwania. |
| [Ustawienia](05-ustawienia.png) | Mały ogon w nagłówku. Menu zaczyna się od Wyświetlacza i kończy pozycją Firmware. |
| [Firmware](06-firmware.png) | Dostarczony znak Lemur.ink po lewej i mały ogon po prawej. Znak i informacje o urządzeniu są na osobnym ekranie Firmware. |
| [Wygaszacz](07-wygaszacz.png) | Data po lewej i śpiący lemur po prawej. Niżej karta z okładką, tytułem, autorem i postępem. Na dole wskazówka wybudzania przyciskiem zasilania. |

## Materiały i punkty wejścia

- [Logo poziome w SVG](assets/lemur-ink-horizontal.svg) — pełny znak z napisem `lemur.ink` do ekranu Firmware i miejsc z szerszym polem.
- [Znak kwadratowy w SVG](assets/lemur-ink-square.svg) i [podgląd w PNG](assets/lemur-ink-square.png) — sam lemur do ikon i małych pól. SVG jest źródłem do skalowania.
- Widoczna nazwa projektu to Lemur.ink. Zacznij od stałych marki w `src/PocketInk.h`, tekstów interfejsu i zasobów logotypu używanych przez `AboutActivity` i Atelier.
- [Ogon w SVG](assets/ogon.svg) — łuk o prawie stałej grubości z zaokrąglonym końcem i naprzemiennymi pręgami. Na A4 pasek ma około 12 px w narożniku oraz 9 px w nagłówku. Dopasuj położenie do dostępnego miejsca w obszarze rysowania. Użyj istniejących poziomów szarości lub ditheringu na docelowym panelu.
- [Śpiący lemur w PNG](assets/spiacy-lemur.png) — sam czarno-biały rysunek, gotowy do konwersji do formatu zasobów firmware.
- `src/components/themes/lyra/LyraTheme.cpp` — `Atelier::sectionDots`, `Atelier::sectionHeader` i `Atelier::cover`. Dopasuj wywołania w `HomeActivity`, `LibraryListActivity`, `SettingsListActivity` i `AboutActivity` do układów pokazanych wyżej. Zachowaj prawdziwe okładki książek.
- `src/activities/boot_sleep/SleepActivity.cpp` — `drawPocketInkSleepContent` i `renderPocketInkSleepScreen` w obecnej wersji źródeł. Zachowaj zachowanie trybów Szybkie wznawianie i Okładka oraz obsługę pustych danych książki i niedostępnej daty.

Porównaj zrzuty symulatora A4 z referencjami. Sprawdź również X4, długi tytuł książki i kolizje motywu z tekstem oraz nawigacją. Kontrast pręg wymaga sprawdzenia na fizycznym E-Ink.

[Źródłowe makiety Penpota](https://design.penpot.app/?screen=workspace&team-id=3db45ae8-1dfd-81ce-8008-fea59d48d3d7&file-id=48990264-9594-81a5-8009-2e4a0ed316fb&page-id=34ab9954-d583-80f2-8009-2fb02fe848b6)
