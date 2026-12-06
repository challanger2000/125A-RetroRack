# Unabhängige DSP-Prüfung — 125A MDA RetroRack V0.1.0

Produktpin `776b2d07c5e2535d89b4dc5ad6a4e414674c4aff`. Linux x86_64 6.18.64, GCC 14.2.0, C++20, Release/Strict FP. Synthesefixturen und übernommene Referenzextrakte lieferten getrennte Messreihen. Referenzdaten und Produktquellen wurden nicht geändert. Die Ergebnisse qualifizieren keinen Windows-Host, ASIO, Hörtest oder ein Release.

## Inventar und Herkunft

`Catalog.hpp` → `RackKernel::prepare/set/process/finite` → vorallokierter zustandsbehafteter Kanalpfad. `Processor::renderEffect` ist darüber die Audio-Integration mit Scratch-Block, Finite-Prüfung, Fehler-Latch, Bypass und Mischung. Probedateien wurden außerhalb des Produkts ausgeführt.

| Produktion | Enthaltene Effekte (insgesamt 35) |
| --- | --- |
| `research/portable-pilot/Pilot.hpp` | Overdrive, RingMod, Envelope, Transient, Image, Limiter |
| `ExtraDSP.hpp` | DeEsser, Round Pan, Bandisto, Loudness |
| `Batch3DSP.hpp` und `src/RackStereoDSP.hpp` | SubSynth, Splitter, Stereo |
| `src/RackDelayDSP.hpp`, `RackThruZeroDSP.hpp`, `RackDubDelayDSP.hpp` | Delay, Thru-Zero, DubDelay |
| `Batch5DSP.hpp` und `src/Rack*DSP.hpp` | MultiBand, Ambience, RePsycho!, Detune |
| `Batch6DSP.hpp` | Tracker, Vocoder |
| `Batch7DSP.hpp`, `src/RackCheckedBuffers.hpp`, `RackDitherDSP.hpp` | Combo, Leslie, Shepard, Dither |
| `Batch8DSP.hpp`, `src/RackCheckedBuffers.hpp`, `TestToneDSP.hpp`, `RackDegradeDSP.hpp` | VocInput, TalkBox, TestTone, Degrade |
| `src/BeatBoxDSP.hpp`, `SpecMeterDSP.hpp`, `LooplexAdapter.hpp`, `DynamicsDSP.hpp`, `RezFilterDSP.hpp` | BeatBox, SpecMeter, Looplex, Dynamics, RezFilter |

Gegen die tatsächlichen Git-Objekte bestätigt `mda-provenance.py` 70/70 Manifest-Blobs (.cpp und .h für 35 FX) aus dem VST2-Mirror `66d0536c142af567bb2fe4f547aa61379faaca00`, 60/60 Steinberg-Processor/Controller-Blobs (30 FX) und den Factory-Blob `828121188409588f4472fa698fd391ef667c9e51` aus `586dc5e6c8012c3e4b01c79389375cbe96bdb1da`. Diese Prüfung bestätigt Pin und Dateiinventar. Die Ausführungsreferenzen verwendeten die getrennten VST2-Extrakte; abweichende SDK-Varianten und Lizenzfreigabe sind eigene Fragen.

### Messungen

| Nachweis | Ausführung und Status |
| --- | --- |
| Extrahierte Original-DSP-Routinen | `tests/probe_original_rack.cpp` am Pin sowie test-only 88,2-kHz-Kopie. 34 FX × 4 Raten × 2 Szenen × 65.536 Stereo-Wörter = 17.825.792 Wörter, 0 numerische Fehler, 248/272 bitidentische Szenen. 8/8 Abweichungen je BeatBox und Dynamics maximal 1,1921e−7 FS. 8/8 RezFilter-Abweichungen maximal 0,0029511 FS bzw. 0,13831 % relativer RMS, mit geänderter Lattice-Realisierung. Drei plus ein stille TestTone-Defaults sind kein Engagement-Beweis; getrennte aktive Szene vorhanden. Gleichheit zum Extrakt ist auf Szenen und gleiche Segmentierung begrenzt. |
| Looplex-Original | `tests/probe_original_looplex.cpp`, 18 Szenen, 147.456 Monitoring-Wörter, 294.876 Playback-Wörter, 597 abweichende aufgezeichnete Wörter bei maximal 1 LSB. Maximale Wiedergabedifferenz 3,05176e−5 FS. Die separate absichtliche Abweichung am ersten vormals unbeschriebenen Frame erreichte 0,189972 FS. |
| Numerik und Instanzisolation | Eigener `mda-kernel-isolation-rt.cpp` mit Vergiftung der Zielpuffer. 35 FX × 4 Raten × 160 Blöcke = 22.400 Vergleiche zwischen isolierter Referenzinstanz und zwei abwechselnd ausgeführten Instanzen. Zweite Instanz erhielt anderen Input und bei geeigneten Effekten periodisch andere Parameter. Keine Differenz der gemeinsamen Szene, kein nonfinite, null erfasste gewöhnliche C++-`new`/`new[]`-Aufrufe, Sentinel-Aufruf erkannt. Einige Default-Fixtures blieben trocken/transparent, daher keine allgemeine Wirkungsaussage. Nicht erhoben wurden direkte malloc-Syscalls, jede Scheduling-Variante und native DAW-Threads. |
| Unabhängige Spektralorakel | `mda-dsp-spectral.cpp`, 12 Fälle. RingMod mit 16 kHz und 0,5 FS Sinus gab die analytischen beiden 0,25-FS-Seitenbänder, einschließlich des an Nyquist gefalteten Bandes (z. B. 15,2 kHz bei 48 kHz). Maximaler Amplitudenfehler ca. 2,59e−6 FS. Overdrive Drive=1, Muffle=0, Unity folgt der signierten Wurzel für .125/.5 FS mit Fehler <9e−8 FS. Gefaltete dritte Harmonische etwa 1/7 des Grundtons (−16,9 dB). Trockene Negativkontrollen an den Aliastönen <1e−5 FS. Diese Aliase folgen der gemessenen Originalarithmetik, keine neue Fehlerklassifizierung oder Empfehlung zur Klangänderung. Andere Spektren, Zweiton-/Intermodulation und Hörbeurteilung bleiben offen. |
| Blockpartitionen ohne Automation | `tests/probe_partition.cpp` 420 diagnostische Zeilen, 0 ungültige Samples, gleicher Blockaufbau exakt. Bei 512→128 Frames nachweisbare stetige Differenzen für Leslie, Degrade und DubDelay; Auswertung unten. Alle anderen Effekte durchlaufen, aber nur 1 Sekunde Default-Szenario und 3 Raten; insbesondere der lange TestTone-Sweep und empfindliche RePsycho!-Retrigger brauchen eigene Fälle. |
| Paced 96 kHz / 64 | Eigener Kernel-Test, Intel Xeon Platinum 8573C, Linux mit 4-CPU-cgroup-Quote und anderer Build-Last, 666,666 µs Periodendauer, 750 Blöcke, Zeitmessungsminimum 0,021 µs. Verarbeitungszeit getrennt von Schedulerlatenz. Gemischte 12-Stufen-Kette Mittel 16,46 µs, p95 59,48, p99 118,93, max 594,59, 0/750 Verarbeitungs- und 2/750 absolute Deadline-Verfehlungen. 12 gleichphasige TalkBox-Stufen 29,17/14,88/538,86/822,14 µs, 3/750 Verarbeitungsüberschreitungen, alle in den 30 analytisch vorhergesagten Fenstergrenzen, 12 absolute. Gestaffelte Kontrollkette 32,98/91,82/165,65/509,55 µs, 0 Verarbeitungsüberschreitungen, 19 absolute. Frühere Wiederholung mit gleicher ausgerichteter Kette zeigte 31/750 Verarbeitungsüberschreitungen bei höherer Last. LPC-Spitzen sind reproduziert, eine reale Host-Deadline nicht. Die 12 identischen Stufen bilden absichtlich einen Belastungsfall. |

## Zusätzliche Fehlerfunde

### Degrade — Hoch — Stille bei üblichen Host-Blöcken

**Repro:** `mda-degrade-partition.cpp`. Zwei gültige Werte für Rate (.10 und .90) × vier Produktionsraten, 4.096 Samples mit konstantem Stereo-Pegel (.125 und −.1875 FS), identische Einstellungen. 512er Blöcke lieferten ausschließlich null. 2.048er Blöcke lieferten Peak 0,1064733 FS und den ersten nichtnull Samplewert exakt am analytisch erwarteten Index 1.338. Das folgt aus der 1.339-Sample-Periode. Gleich-Partition-Wiederholung war exakt. Rate=.50 als positive Kontrolle bleibt bei 512 Frames hörbar. Validität/Finite-Checks meldeten Erfolg.

**Ursache:** `research/portable-pilot/RackDegradeDSP.hpp:28` setzt bei fehlender Energie am ersten Nachfilterintegrator `buf0` und `buf5` auf null und schreibt den neuen `tcount` nur im Gegenpfad. Ist der kalte Host-Block kürzer als das Decimator-Fenster, erreicht kein Block die erste Quantisierung. Der Kontrollfluss stammt aus der extrahierten Legacy-Routine. Er wirkt sich auch auf nichtstille Tail-Pfade bei wechselnden Blockgrenzen aus.

**Praxis:** Beim Herunterregeln der Rate kann das Signal bei üblichen 512er Blöcken komplett verschwinden und in größerer Offline-Partition wieder auftauchen. Degenerierte Test-Defaults und Rechnungen innerhalb derselben Partition erfassen das nicht. Die Korrekturentscheidung sollte den Decimator-Zähler und die Vorquantisierungszustände von der Denormal-Reinigung der Filter trennen. Wellenform/Decimation/Quantisierungskennlinie separat gegen die Originale absichern.

### RePsycho! — Mittel — Retrigger hängt von Callback-Grenze ab

**Repro:** `mda-repsycho-partition.cpp`. Identische 1.024 Stereo-Samples mit Auslösung bei 0 und erneuter Auslösung bei 768. Hold=0, Threshold=0, 100 % wet. Aufteilung [512,512] und [512,256,256]. Vier Raten × beide Qualitätsmodi, überall 160 abweichende Stereo-Wörter der 80-Sample-Überblendung. Low Quality lieferte am Frame 768 −0,150000006 FS bei Auslösung im Block und 0 FS am Blockanfang; High Quality −0,200000003 FS und 0 FS. Wiederholung desselben Blockplans exakt, ohne zweiten Trigger beide Partitionen exakt.

**Ursache:** `src/RackRePsychoDSP.hpp:11` initialisiert `x/x2` bei jedem Aufruf mit null. Bei Retrigger steht der bisherige letzte Samplewert nur innerhalb desselben Aufrufs als Quelle `xx/xx2` der Überblendung zur Verfügung. Derselbe Legacy-Kontrollfluss steht im getrennten Originalextrakt. Der Materialunterschied folgt allein dem Host-Blockplan. Korrektur nur nach Entscheidung zur Originaltreue, mit gezielter persistenter Überblendungsquelle und Legacy-Grenzfallvergleich.

### Leslie und DubDelay — Mittel — Callback-abhängige Modulation

**Repro:** Produktdiagnostik mit exakt gleicher sekundenlanger Stereotonszene und Defaults, feste 512- gegen 128-Frames. Leslie an 44,1/48/96 kHz Peakdifferenzen 0,382 / 0,365 / 0,249 FS; RMS-Differenzen 0,07685 / 0,07417 / 0,05129 FS. DubDelay an 96 kHz Peak 0,04319 FS, RMS-Differenz 0,006501 FS, bei 44,1 und 48 kHz lag die nasse Wiederholung außerhalb oder ohne messbare Differenz der Kurzszene. Gleich-Partition-Negative exakt.

**Ursache:** `src/RackCheckedBuffers.hpp:56` startet Leslie-Rotorinterpolation und Momentbeschleunigung mit lokalem `k=0` pro Aufruf und verschiebt so den Takt der eigentlich periodischen Aktualisierung. `src/RackDubDelayDSP.hpp:10` setzt `k=0`, `ddl=0` und `db=dlbuf` neu, wodurch die 100-Frame-Steuerfrequenz auf die Callback-Grenze zurückfällt. Beides stammt aus den extrahierten Legacy-Routinen. Bei gleicher Partition bleiben die Klangformeln kontrollierbar, während zwei Hosts mit 128 und 512 Frames bereits ohne Automation andere Verläufe erhalten. Vor einer Änderung zwischen Originaltreue zum historischen Callback und invariantem Verhalten entscheiden, danach internen Takt von Host-Callback entkoppeln. End-to-End-Zweitprobe am lokalen VST3-Modul startet nach dessen Build.

### Testsystem — überlebende Ausführung trotz fehlerhafter Audiospur

- `tests/probe_partition.cpp` dokumentiert Differenzen, gibt nur bei Fehlern im Gleich-Partition-Kontrollfall oder bei ungültigem PCM ungleich null zurück. Die 420 Zeilen liefern Diagnose und einen grünen Status, auch bei den oben gezeigten großen Abweichungen. Bei fachlich geforderter Partitionsinvarianz ist dies keine Release-Schranke.
- `tests/test_rack_degrade.cpp` und `test_degrade_modulation.cpp` validieren weitgehend dieselben Blockpläne für Kandidat und Referenz oder konzentrieren sich auf Live-Filter-Modulation. Eine Nullspur bei Periode > Host-Block kann dieselbe Prüfung bestehen. `test_all_kernels` erkennt nicht beschriebene Vergiftungswerte jetzt, korrekt geschriebene Nullen bleiben absichtlich gültig in diesem Finite-Test. Ein unabhängiger Nutzsignal- und Grenztest braucht mindestens den oben ausgeführten kurzen und langen Host-Blockplan.
- Der eigene Dry-Kontrollpfad für RingMod/Overdrive und die No-Retrigger-, fachlich gleichen Blockplan- und schnellere Degrade-Rate-Kontrollen wurden ausgeführt. Eine Produktionstestmutation oder negative Original-Freigabe wurde nicht behauptet.

## Reproduktion und offene Abdeckung

Die genannten eigenen .cpp-, .py- und Logdateien befinden sich gesammelt unter `/workspace/scratch`. Portable Programme reproduzieren mit `g++ -std=c++20 -O2 -DNDEBUG -ffp-contract=off -fno-fast-math -I /workspace/retro-mda-audit/MDA-RetroRack/src <Probe>.cpp -o <Probe>` und anschließendem Aufruf. Projektproben wurden aus `MDA-RetroRack/tests` mit denselben FP-Optionen gebaut. Das vollständige externe Original-Standalone-Presetinventar, jeder diskrete Bereich, Spektren aller nichtlinearen FX, reproduzierbare Musikprogramme, Windows/ASIO, reale DAW, Hörfreigabe und plattenbezogene Transportprofile bleiben offene Prüffelder.

## Linux-VST3-Zweitprobe

Die Original-Linux-Fixture scheiterte beim Build am Makro `Status` aus Xlib. Vor den Projekt-Includes der generierten Wrapperdatei unter dem Build-Verzeichnis wurde für die Audit-Fixture ausschließlich `#undef Status` ergänzt. Tracked Quellen hatten keinen Diff. Diese diagnostische Fixture hat SHA-256 `d862286d62cc034a4bcf44c3c6b5deea1b01d8f47d013a824a6f3b35d4d9dbe7`. Sie lief unter Linux/Xvfb. Die vier Befunde oben wurden über tatsächliche exportierte VST3-Factory, Komponente und Audioverarbeitung unabhängig als 24 Fälle erneut geprüft.

- Degrade: Zwei Rate-Werte × vier Raten. 53-/73-Hz-Stimulus bei .5/.35 FS. 512er Render exakt stumm; 2.048er Render erreicht Peaks von 0,0530769 bis 0,2673532 FS. Alle gleich partitionierten Realtime-/Offline-Paare exakt. Die schnellere Rate=.50 liefert in 512er Blöcken 0,267929 bis 0,268646 FS.
- RePsycho!: Zwei Qualitätsmodi × vier Raten, überall 160 abweichende Wörter (Peak 0,15 oder 0,20 FS). Gleiche Partition und unterschiedlicher Prozessmodus sowie der No-Retrigger-Kontrollfall bleiben exakt.
- Leslie: 4/4 unterschiedliche Verläufe bei 512→128 Frames, Peaks 0,254775 bis 0,381483 FS, RMS-Fehler 0,050688 bis 0,076245 FS, 87.940–191.735 ungleiche Wörter. Gleich partitionierte Moduswechsel exakt.
- DubDelay: 512→128 erzeugt bei 88,2 kHz 14.574 ungleiche Wörter, Peak 0,0291511 FS, RMS 0,00338965 FS; bei 96 kHz 30.174, Peak 0,0419801 FS, RMS 0,00625912 FS. Zwei Kurzszenen bei 44,1 und 48 kHz blieben auch über die Partition hinweg exakt. Gleich partitionierte Moduswechsel bei allen vier Raten exakt.

`mda-dsp-public.cpp`, `mda-host-loader-audit.hpp` und `mda-dsp-public.log` dokumentieren das öffentliche ABI. GNU-Build mit C++20, Release/Strict FP, dem öffentlichen SDK-Include unter der JUCE-Pin und `-ldl`. Aufruf `mda-dsp-public <Linux-Modul>` mit der vorbereiteten Xvfb-Anzeige, Exit 0 bestätigt die **Reproduktion der Fehler**. Die Analyse ordnet sie dem Blockplan zu, weil die gleich partitionierten Moduswechsel kontrolliert wurden.

## Separat kompiliertes Steinberg-Original

Die offizielle SDK-Stichprobe `mda-vst3` vom verifizierten Pin wurde als eigener Linux-VST3-Build kompiliert. SHA-256 `43cc33e3916f58aed599399181368d8075c845d1b2e116cfe5b5f2a46e244f6d`. Eigenes Hostprogramm `mda-sdk-original-compare.cpp` lädt beide Module über die öffentliche Factory. Beim Original wird nach gültigem Processing-Setup der eigene Defaultzustand gespeichert und wieder eingelesen, damit die Setzerkoeffizienten zur aktuellen Rate gehören. Rack-Fixture nutzt die im Rack vorgesehenen Defaultwerte. Der erste Harness-Versuch nahm irrtümlich an, `setProcessing` müsse zwingend Erfolg statt dem dokumentierten `kNotImplemented` des optionalen Eintrittspunkts liefern. Nach Korrektur des Hosts und erneuter Ausführung aller Fälle sind die Resultate:

- 30 FX × vier Raten = 120 Fälle, 5.898.240 Stereo-Wörter, 0 nichtendliche oder ungeschriebene Samples. 39 numerisch exakt, 25 mit maximal 1e−6 FS Abweichung, 56 über diesem deskriptiven Grenzwert. Dazu gehören die vier stillen TestTone-Defaults. Dieses Diagnoseergebnis ist kein Originaltreue-PASS.
- Bei jeder Rate über 1e−6 FS lagen Ambience, BeatBox, Combo, Degrade, Detune, Dither, Leslie, Limiter, MultiBand, RePsycho!, RezFilter, TalkBox, Thru-Zero und Tracker. Jeweils unterschiedliche Initialisierung/State-Wiederanwendung plus die dokumentierte VST2-Implementierungsquelle, RNG und bewusste Anpassungen verhindern, daraus 14 neue Defekte abzuleiten. Dies begrenzt die Aussage „original“ auf die konkret gewählte Quellvariante und die dafür geprüften Einstellungen. Insbesondere TestTone und SpecMeter brauchen Wirkungsmessung außerhalb dieses Standard-PCM-Vergleichs.
- Größte beobachtete Differenzen u. a. BeatBox 1,2708 FS Peak, Detune 1,0853 FS, Combo 0,4555 FS, Tracker 0,4206 FS. Vollständige Zeilen und beide Vergleichs-Wellenformen zusammenfassende Kennzahlen stehen in `mda-sdk-original-compare.log`. Vor einer Freigabe erfordert dies eine ursächliche Zuordnung pro Effekt, plus Gegenprobe mit explizit gleichwertigen Einstellungen der verschiedenen Originalvarianten.
