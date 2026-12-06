# Unabhängiger Audit von 125A MDA RetroRack V0.1.0

**Status: PARTIAL / NOT VERIFIED. Entscheidung: NO-GO für eine Freigabe.**

## Prüfgegenstand

Geprüft wurde `challanger2000/125A-RetroRack`, Verzeichnis `MDA-RetroRack/`, Commit `776b2d07c5e2535d89b4dc5ad6a4e414674c4aff`. Der Commit ist Vorfahr von `origin/develop/mda-v0.1.0` bei `14f59944e074b6400b82f27983aeae683697116c`. Der Diff zwischen beiden Ständen enthält ausschließlich zwei Audit-Dokumente. Der Handoff wurde am Branch-Stand gelesen und als Sekundärquelle behandelt. Das Entwicklungsziel ist Windows x64 VST3 mit 35 Effekten einschließlich Generatoren und Analyzer. Ein freigegebenes MDA-FULL-Paket und ein Demo-Zweig waren für diesen Stand nicht belegt. EMU V1.0 ist ein eigenes Produkt.

Eigene Ausführung auf Debian 13 x86-64, GCC 14.2.0, CMake 3.31.6, Intel Xeon Platinum 8573C, Cloud-VM mit vier zugeteilten CPU-Kernen. GUI-Tests verwenden einen isolierten Xvfb-Server. JUCE-Pin `dabd5ad13cd869cba41046947fffc8e5ce5cd662`, Steinberg-SDK für den separat gebauten Validator `3cdf9ca5d1f5b1b21e0a86832aa4abe55607bd96`.

Engineering-Pin `3ddf6bda8e480c885a75ff7604405646dcbac69f`. Gelesen wurden insbesondere START-HERE, der vollständige Audit Completion Contract, Release QA, Realtime QA, Audio Fixture Policy, Professional Plugin Behavior, AI-Assisted Engineering, Repository Workflow und Source Baseline Gate. Die Guardrails wurden gezielt für die geprüften Pfade konsultiert. Eine vollständige Lesequittung für das gesamte Regelwerk und den gesamten Produktions- und Testcode liegt nicht vor.

Der historische Handoff zum Windows-Lauf 47564380570 nennt 47/47 Validator, 43 PASS und 3 WARNING im Tester sowie kein versiegeltes Paket. Die dort genannte PE-Datei lag dieser Prüfung nicht vor. Die historischen Werte zählen nicht als eigener Windows-Nachweis.

## Ausgeführte Basisprüfung und Testsystem

- **72/72 portable Release-CTests**, 0 FAIL, 0 SKIP, 19,42 s. JUnit und Einzeltestliste befinden sich im Belegarchiv.
- Die vier optionalen Kernel-Poison-Aufrufe absolvierten in Kommando-Reihenfolge 735, 735, 245 und 735 Szenen ohne Fehler. Einige Raten werden dabei wiederholt. Der optionale BeatBox-Finite-Oracle meldete 1.538 ungültige und 512 endliche falsche Werte als erkannt und prüfte 3.584 Playback-Frames. Dies sind Zusatzläufe bestehender Tests.
- **5/5 gezielte ASan-/UBSan-/Leak-Prüfungen**. Ausgeführt wurden AutomationBlock, BeatBoxHostOracle, ProjectStream, RecordedPcmWire und SetterHistoryWire. Keine Sanitizer-Meldung auf diesen Pfaden.
- **Testsystem T01 – Finite Ausgabe belegt keine Effektwirkung.** Die unabhängige Kopie von `test_all_kernels` ersetzte ausschließlich den Kernelaufruf. Ohne Schreibzugriff erkannte der Release-Oracle 980 Fehler und 0 abgeschlossene Szenen (Exit 1). Mit kopiertem Eingang akzeptierte er 980 von 980 trockene Szenen (Exit 0). Der Test arbeitet für Schreibvollständigkeit und Finitheit. Die Effektwirkung braucht den separaten Original-/Engagement-Oracle.
- **Testsystem T02 – Timingüberschreitung ist im öffentlichen Modus rein diagnostisch.** `test_callback_timing` prüft die Statistik anhand von Handwerten. `vst3_host.cpp::callbackTimingTest` zählt tatsächliche Budgetüberschreitungen, behandelt sie im Exitstatus aber diagnostisch. Für einen Release-Gate sind vorab definierte Praxisszenarien und eine gesonderte Auswertung von Deadline, Ausreißern und Betriebssystemlatenz nötig.

## Quell- und Funktionsinventar

Der Prüfcommit enthält 384 MDA-Einträge: 44 unter `src/`, 166 unter `research/portable-pilot/`, 142 unter `tests/`, 27 unter `docs/`, einen Ressourcenhinweis und vier Einstiegs-/Build-Dateien. Die drei MDA-Workflows liegen außerhalb des Projektverzeichnisses. Das Belegarchiv enthält die vollständige Git-Dateiliste mit Blob-IDs und den Universal-Ctags-Funktionsindex. Dieser indiziert 423 Definitionen und 54 Deklarationen unter `src/`, 593 Definitionen und zwei Deklarationen unter `research/` sowie 579 Testfunktionen über 211 C++/CMake-Dateien. Makros, Lambda-Ausdrücke und generierte Wrapperpfade erfasst der automatische Index nur eingeschränkt. Instrumente, E-MU-Quellen, 192 kHz und Linux als Auslieferungsplattform liegen außerhalb des deklarierten Zielprodukts.

| Oberfläche | Pfad | Verhalten und Gegenprobe |
| --- | --- | --- |
| Factory, Busse und Lifecycle | `CMakeLists.txt`, `PatchVst3.cmake`, `Processor`, JUCE/VST3 | Stereo-Float32, vier Standardraten, Setup, Activate/Stop, Aushandlung, gültige und abgelehnte Callbacks |
| Graph und Mischen | `Catalog` → `Processor` → `RackKernel`, `RackPilot`, `RackCheckedBuffers` → `OutputTrim` und `OutputPeak` | Bank-ID nach Move/Remove, 5-ms-Bypassrampen, Stereo-Dry/Wet, Unity/Mute/Trim, ungekappte Pegel, Latch, Bypass-Wiedereinstieg |
| Automation | `PatchVst3` → `AutomationBlock`, `Curve`, `Render`, `Stages`, `HostParameterGroup`, `ParameterBank`, `ParameterText`, `ParameterWriteActivity` | Stufen und Rampen an konkreten Samples, falsche Offsets, stale Epoch, Controller beim Start/Stop, Arbeit im Callback |
| Zustand und Ressourcen | `ProjectStream`, `ProjectRecallOrder`, `ProjectCaptureMailbox`, `ProjectLoopState`, `ProjectPcmRecords`, `RecordedPcmWire`, `RecordedPcmRate`, `SetterHistory`, `VocInputSeed` | MDR-Wire, CRC, Fragmentierung, fehlerhafter Stream, neuestes Recall, Rollback, Speicherbudget, historischer Setzerzustand |
| Aufnahmen | `LooplexAdapter`, `BeatBoxCapture`, `BeatBoxDSP`, `BeatBoxKitWire`, `BeatBoxKitRate` | Aufnahme, Export/Recall, wiederholte Aktivierung, Konvertierung, gemischte nichtleere Aufnahmen und Stereo-PCM |
| GUI | `Editor.cpp`: Add/Popup, Up/Down/Remove, Modulbypass, zugewiesene Regler, Text/Reset, Master, Trim, Peak/Bestätigung, Save/Load, Resize und Recall-Epoche | Das separate GUI-Belegkapitel listet alle 211 Regler nach Lane sowie Steuersignal, Gesten, Speicherpfad und Abdeckung. |
| Build und Paket | drei MDA-Workflows, `run_independent_qa.ps1`, CMake, JUCE, SDK und Branding | Release-Flags, Pin-Gegenprobe, Manifest, Lizenzinhalte, Build-/QA-Identität |

Die Effektinventur führt über `Catalog.hpp` und `RackKernel.hpp` zu den Kerneln. Der DSP-Belegabschnitt ordnet alle 35 Effekte den konkreten Implementierungen und Originalblobs zu: Overdrive, RingMod, Envelope, Transient, Image, Limiter, DeEsser, Round Pan, Bandisto, Loudness, SubSynth, Stereo, Splitter, Delay, Thru-Zero, DubDelay, MultiBand, Ambience, RePsycho!, Detune, Tracker, Vocoder, Combo, Leslie, Shepard, Dither, VocInput, TalkBox, TestTone, Degrade, BeatBox, SpecMeter, Looplex, Dynamics, RezFilter. Die fünf zusätzlichen Originale gegenüber dem Steinberg-FX-Sample-Katalog sind Envelope, Transient, VocInput, Vocoder und Looplex.

## Bestätigte Befunde

### F01 · Hoch · Degrade verstummt bei üblichen Blockgrößen

An vier unterstützten Raten führen Rate .10 oder .90 mit 512er Blöcken zu exakt null Ausgabesamples. Der identische VST3-Render bei 2.048 Frames erreicht Peaks von 0,0531 bis 0,2674 FS. Bei Rate .50 bleibt der 512er Render hörbar. Kernel- und öffentliche ABI-Probe stimmen in der Ursache überein. `research/portable-pilot/RackDegradeDSP.hpp:28` speichert den Decimator-Zähler im stillen Nachfilterzweig nicht. Kalte Blöcke kürzer als das 1.339-Sample-Fenster kommen deshalb nie am ersten Quantisierungsschritt an. Reproduktion in `mda-degrade-partition.cpp` und `mda-dsp-public.cpp`. Decimator-Fortschritt von der Denormal-Reinigung trennen und Kennlinie, Onset und wechselnde Blockgrenzen gegen die Originale prüfen.

### F02 · Mittel · RePsycho!, Leslie und DubDelay ändern den Render mit der Callback-Partition

Bei RePsycho! fallen 160 Stereo-Wörter im 80-Sample-Retriggerfenster unterschiedlich aus. Der erste Samplewert beträgt je nach Qualität −0,15 bzw. −0,20 FS innerhalb eines Blocks gegenüber 0 FS am Beginn eines neuen Blocks. Ohne erneuten Trigger sowie bei gleicher Partition war PCM exakt. In `RackRePsychoDSP.hpp:11` startet der letzte Ausgabewert erneut bei null. Bei Leslie waren in vier Raten mit 128 statt 512 Frames 87.940–191.735 Stereo-Wörter unterschiedlich, mit bis zu 0,3815 FS Spitzendifferenz. Ursache ist der Neustart der Rotorinterpolation pro Callback in `RackCheckedBuffers.hpp:56`. DubDelay zeigte bei 88,2 und 96 kHz Unterschiede bis 0,0420 FS, bei 44,1 und 48 kHz blieb die Kurzszene exakt. In `RackDubDelayDSP.hpp:10` beginnt der 100-Frame-Steuertakt pro Block von vorn. Gleiche Partition in Realtime und Offline war in allen Fällen exakt. Die drei Legacy-Pfade können beim Export hörbar von der Live-Wiedergabe abweichen. Vor einem Eingriff die gewünschte Originaltreue für diese Grenzfälle festlegen und dauerhafte Überblendungs-/Modulationszustände gegen Originalverläufe testen.

### F03 · Hoch · Kontextloser Callback ändert den Automationszustand

Die öffentliche ABI-Probe mit konstantem Stereo-Eingang und analytischer Gain-Referenz meldete 12 FAIL und 13 PASS. Bei allen vier Raten bewirkten ein gültiger kontextloser Flush, kontextlose Audiobearbeitung oder ein zurückgewiesener Queue-Aufruf mit STOP eine unerwartet wirksame Controller-Änderung. Soll L/R 0,25/−0,5 FS und ursprünglicher Zustand. Ist 0,790569/−1,581139 FS und geänderter Zustand (+10 dB). Der explizite Playing-Flush erhielt die Ausgangswerte, ein gültiger STOP oder `setProcessing(false)` erlaubte den vorgesehenen Edit. Ein gültiger Flush mit Null-Kanal-Busdeskriptor bestand. Der gepinnte geerbte Wrapper setzt `vst3IsPlaying` bei fehlendem optionalen `ProcessContext` auf false und veröffentlicht Kontextzustand vor der Queue-Annahme. Den zuletzt akzeptierten Kontext erhalten und erst nach validierter Verarbeitung oder explizitem Lifecycle-STOP aktualisieren. Reproduktion `mda-host-transport.cpp`.

### F04 · Mittel · Modul-Bypass verschiebt DSP-Phase beim Wiedereinschalten

RingMod, unveränderte gespeicherte Einstellungen, Bypass ein bei Sample 512 und aus bei 1.536. Bei 44,1/48/88,2 kHz ändern sich beim Wiedereinschalten alle 1.024 Stereo-Wörter der Vergleichssequenz, bis 0,4330 FS. Bei 96 kHz passiert der Unterschied im gewählten Blockplan nicht. Ohne Bypass und bei gleicher Partition stimmen Realtime und Offline bitgenau überein. Der Render in `Processor::renderEffect` verarbeitet den gesamten Abschnitt, wenn die Rampe beim Eintritt noch läuft. Wenn danach trocken geschaltet ist, stoppt die Kernelphase. Damit hängt der Stopppunkt von der Segmentlänge ab. Den Fortschritt am exakten Rampenende definieren und gegen mehrere Blockpläne prüfen. Reproduktion `mda-host-bypass-partition.cpp`.

### F05 · Hoch · Speichern während eines laufenden Automation-Callbacks wird pauschal abgelehnt

Ein zweiter Thread ruft die öffentliche `IComponent::getState`-Methode während eines kontrolliert angehaltenen Queue-Lesevorgangs auf. Sowohl beim aktuellen Wert als auch bei einer echten Änderung kommen Status 1 und 0 Bytes zurück. Vorher und nachher serialisiert derselbe Host jeweils einen kohärenten 144-Byte-Zustand und liefert das erwartete Stereo-PCM. `Processor.cpp:633` behandelt den globalen `HostParameterGroup`-Zustand als Wiedereintritt und verwirft auch den getrennten GUI-/Host-Thread. Das SDK dokumentiert `getState` als UI-Thread-Aufruf während Processing. Autosave/Projekt-Save kann folglich ohne prüfbaren Zustand zurückkehren. Reentranten Aufruf von regulärem UI-Save trennen und einen kohärenten vorigen oder veröffentlichten Zustand liefern. Regression mit beiden Threads, unveränderter Queue und wirksamer Queue, plus Fallback für aufgezeichnete PCM. Reproduktion `mda-state-probes/public_state.cpp`.

### F06 · Mittel · Finaler Teil-Read des Steinberg FileStream wird abgelehnt

Die originale SDK-Klasse liefert am Dateiende `kResultFalse` mit verbleibenden gültigen Bytes. Der Adapter wertet das als EOF mit Daten und `ProjectStream::readAll` lehnt ab. Nachgewiesen mit 28 gültigen Bytes am exakten Helfer und mit 144 Bytes am öffentlichen VST3. Der alte Projektzustand und Unity-PCM bleiben intakt. SDK-`ReadOnlyBStream` mit denselben Bytes akzeptiert und stellt +10 dB wieder her. Nicht jede .vstpreset-Route ist betroffen, da der offizielle Preset-Reader mit begrenzten Substreams arbeitet. Finale Teil-Reads im Adapter mit exakten Byte-Grenzen behandeln und anschließend CRC/Größe prüfen. `test_project_stream.cpp` verlangt derzeit Ablehnung von EOF mit nichtnull Länge. Regression muss die echte SDK-Klasse einschließen. Reproduktion `mda-state-probes/stream_eof.cpp` und `public_state.cpp`.

### F07 · Hoch · Speichern kann eine andere vorhandene Datei überschreiben

Der tatsächliche JUCE-Dateidialog warnt beim Namen `song.mdarack`. Wird stattdessen der neue Name `song.txt` ausgewählt, folgt keine Warnung und die vorhandene `song.mdarack` wird bytegenau durch den neuen Projektzustand ersetzt. `Editor.cpp:220–245` ändert die Endung nach der Dialogprüfung und ruft `replaceWithData` auf dem umgeschriebenen Pfad auf. In der X11-Gegenprobe wurde die korrekt warnende Auswahl abgebrochen, danach wurde der zweite Save ausgelöst. Den endgültigen Pfad vor der Bestätigung festlegen oder Fremdendungen ablehnen. Den Windows-Dateidialog separat verifizieren. Reproduktion `mda-gui-independent.cpp file`.

### F08 · Mittel · Dokumentierter Linux-Fixture-Build kompiliert unverändert nicht

Xlib definiert `Status` als Makro. Der generierte Wrapper bindet danach `ProjectStream.hpp` ein, wo das Produkt `project_stream::Status` deklariert und verwendet. Der unveränderte Linux-Fixture-Build bricht deshalb mit GCC ab. Für den diagnostischen ABI-Lauf wurde ausschließlich in der generierten Wrapperdatei unter dem Buildverzeichnis vor den Projekt-Includes `#undef Status` ergänzt. Produktquellen und Shared-Code-GUI blieben unverändert. Die diagnostische Modul-SHA lautet `d862286d62cc034a4bcf44c3c6b5deea1b01d8f47d013a824a6f3b35d4d9dbe7`. Den Makro-Namenskonflikt im geregelten Wrapper beheben und den dokumentierten Linux-CI-Pfad kompilieren. Windows ist vom Xlib-Konflikt nicht betroffen.

### T03 · Mittel · Abhängigkeitsprüfung akzeptiert geänderten JUCE-Arbeitsbaum

Die unveränderte CMake-Pin-Funktion akzeptiert die korrekte HEAD-SHA auch mit einer getrackten Änderung im Wrapper. Falsche HEAD-SHA wurde verworfen, sauberer Pin akzeptiert. `PatchVst3.cmake` liest den Arbeitsbaum. Das beeinträchtigt lokale Reproduzierbarkeit. Kritische Blob-Identitäten oder den sauberen Dependency-Arbeitsbaum zusätzlich prüfen. Reproduktion `mda-gui-build-pin.py`.

### P01 · Release-Blocker · Logo, Notices und Windows-Paketnachweis

Die Workflow-Konfiguration übergibt keinen `MDA_BRANDING_SOURCE`. Das vom CMake-Pin erwartete autorisierte Master-SVG wurde separat bytegenau bestätigt. Der Seal-Schritt kopiert die allgemeinen Dritthinweise und die MDA-MIT-Lizenz, jedoch weder den exakten VST3-SDK-MIT-Lizenztext samt Copyright noch die exakten einschlägigen JUCE-/integrierten Abhängigkeitshinweise. C++-Runtime, autorisierter JUCE-Lizenzpfad und vollständige Auslieferungsprüfung auf sauberem Windows sind nicht verifiziert. Das Muster ist schon im Selbstbericht vermerkt und liegt auch im Prüfcommit vor. Die Release-Staging-Dateiliste und Abhängigkeiten anhand des tatsächlichen autorisierten Artefakts prüfen.

### Weitere Testlücken

Die öffentliche Standardparitätsprüfung prüft ausgewählte Parameter, einzelne Signaltypen und vier Raten. Das Repo-eigene Partition-Diagnostic protokolliert Abweichungen, ohne sie im Exitstatus zu beanstanden. Der GUI-Recall-Ordnungstest stellt die Ticket-Sequenz nach und prüft nicht den Eintrittspunkt im physischen FileChooser. Im allgemeinen PowerShell-Tester-Passpfad genügt eine positive Validator-Anzahl mit null FAIL. Die statisch zulässige Unterdeckung wurde unter PowerShell nicht separat ausgeführt. Eine mögliche Sperre in JUCEs Benachrichtigungspfad für geänderte Host-Queues bleibt ein Quellhinweis ohne kontrollierte Timing-Verifikation.

## Anforderung zu Ausführung und Ergebnis

PASS bezieht sich jeweils auf die ausgeführte Szene. Die übrigen Teile der Anforderung stehen separat.

| ID | Erwartetes Verhalten und Prüfpfad | Tatsächliche Ausführung und Ergebnis | Status |
| --- | --- | --- | --- |
| R01 Factory/Bussystem | Layout erkennen, unterstützte Profile aktivieren, ungültige ablehnen. Factory → Bus → Processor. | Diagnostisches Linux-Modul, Steinberg SDK 3.8.1 **47/47**, öffentliche Modi rates und activation-guard Exit 0. In den 47 sind laut Validator auch für Float64 nicht anwendbare Fälle enthalten. Windows-Binärdatei und clean-machine Installation nicht ausgeführt. | PASS im geprüften Linux-Pfad |
| R02 35 Originaleffekte | Jeder Effekt verarbeitet bei geeigneter Eingabe, originale und absichtlich angepasste Verläufe einzeln zuordnen. | 278 Szenen der integrierten öffentlichen Referenzsuite einschließlich SubSynth, 980 Finitheitsszenen, 70/70 VST2-Mirror- und 60/60 Steinberg-Blobs. Extraktvergleich 248/272 exakt, übrige in den untersuchten Fällen numerisch beschrieben. Separat gebautes offizielles Steinberg-Modul für 30 FX: von 120 Paaren 39 exakt, 25 weitere bis 1e−6 FS, 56 darüber. Die Originalvariante, Defaultinitialisierung und Abgleich nach Rate sind mögliche Erklärungen und pro Effekt offen. | INCONCLUSIVE für vollständige Klangtreue |
| R03 Spektrum, Aliasing und Numerik | Analytische Pegel, vollständige endliche Ausgaben, stabile Instanzen. | 12 unabhängige Spektral-/Pegelproben RingMod und Overdrive einschließlich erwarteter Original-Aliase. 22.400 Kernel-Isolationsvergleiche, kein nonfinite, null erfasste gewöhnliche `new/new[]`-Aufrufe. Vollständige Zweiton-/Pegel-/Denormal-Matrix und programmbezogener Hörvergleich fehlen. | PASS für diese Proben, restliche Matrix NOT RUN |
| R04 Kollektion, Modi und Blockgrößen | Dieselben Ereignisse ergeben beim Live-/Offline-Modus dieselbe PCM-Folge. | Gleiche Partitionskontrollen exakt. Gegenproben mit 64/128/256/512/2.048 Frames und vier Raten reproduzierten F01/F02/F04. | FAIL |
| R05 Automation und stabile IDs | Samplegenaue Stufen, Rampen, Gruppen und unveränderte nicht betroffene Lanes. | Öffentliche Modi offsets, automation-ramp, isolation, endpoints, publication und callback-ownership Exit 0. Offset 59 und Anlagenkontrollen erfolgreich. Neue Kontext-/Rollback- und Bypass-Gegenproben F03/F04 schlagen fehl. | FAIL für Gesamtpfad |
| R06 Graph, Master, Trim, Meter | Ordnung beeinflusst serielle Bearbeitung, ID über Reorder stabil, Bypass und Trim mit exaktem Stereo-Gain, kein Limiter. | Stock state, output-trim, master-recall, module-bypass-lifecycle Exit 0. GUI-Verifikation zeigt 1,25/−1,50 FS ungekappte PCM und Warnung quittierbar. 262.144 bitidentische Stereo-Wörter im Spektrumpfad, 12 Negativkontrollen. Geänderte Bypass-Partition offen nach F04. | PASS für geprüfte Basiswege |
| R07 Zustand und Wiederherstellung | Ungültiger Zustand erhält letztes Projekt, neueres Recall gewinnt, Save liefert kohärente Bytes während Processing. | Stock state, reject, recall-order und atomic-save Exit 0. Öffentliche Gegenprobe mit parallelem UI-Aufruf und Teil-Read scheitert F05/F06. Die Atomic-Save-Standardprobe belegt gezielte Ablehnung von reentrantem Save auf demselben Thread. | FAIL für Gesamtpfad |
| R08 Looplex/BeatBox/SetterHistory | Gültige bestehende und aufgezeichnete PCM-Daten speichern, wiedergeben, migrieren sowie Ressourcen freigeben. | Stock Looplex-/BeatBox-/VocInput-Modi Exit 0. 18 Original-Looplex-Szenen mit bis 1 LSB Speicherabweichung sowie dokumentierter Erstsampel-Abweichung. Neue Mischszene mit nichtleeren Looplex- und BeatBox-Daten, Limiter-Setzerzustand, Master und Trim: 83.430 Byte exakt kalt/aktiv, je Rate 640 Stereo-Frames bei maximal 2,73e−9 FS Fehler. Doppelte Bank trotz gültiger CRC abgelehnt. GUI resource: drei Ablehnungen, drei Kontrollen, Endbudget 0. UI-Aufnahme im Zielhost und jede Ratenkombination bleiben offen. | PASS für geprüfte Proben |
| R09 Historische Korrekturen | Reset, Text, STOP/GUI-Recall, Limiter, Thru-Zero, TestTone und Labels auf Kandidat nachprüfen. | 44 bekannte Host-Szenen ohne Reproduktion, 21 Host-Textfälle und vier Kontrollen, 18 GUI-Szenen und zehn Kontrollen. Eigene 211 Default-/Gestenproben bestanden. 35 Original-CPP-Blobs und 211 Labels geprüft, davon 204 normalisiert gleich und sieben dokumentierte deskriptive Umbenennungen. F03 erweitert Stop-/Flush-Scope. Physisches Windows-Recall und alt/neu auf realem DAW-Projekt weiter offen. | PASS für historische Szenen |
| R10 GUI und Dateien | Sichtbarkeit/Hit, Feedback, Undo-Sicherheit, korrektes Dateiziel, Host-Lifecycle. | 422 Bankwertprüfungen, 189.900 Checks in anderen Lanes, 10 transformierte Treffertests bei 552/920/1380 px, Resize- und Reopen-Kontrollen. Echter Linux-JUCE-Fallbackdialog reproduziert F07. Windows-HWND, OS-DPI und realer Host fehlen. | FAIL |
| R11 Echtzeit und Ressourcen | Stabiler Betrieb innerhalb des Blockbudgets, begrenzte Callback-Arbeit und saubere Freigabe. | Öffentliche ungetaktete Diagnose 86 Profile, 43.000 Aufrufe, 93 Budgetüberschreitungen. 80 betreffen 12 aktive TalkBox-Stufen. Zwei betreffen eine aktive TalkBox, vier 12 Leslie, sieben 12 TalkBox im Basisprofil. Die vierstufige Praxisprobe meldet 0/5.500. Getakteter Kernelpfad 96 kHz/64 mit gemischter 12er-Kette p95 59,48 µs, p99 118,93 µs, max. 594,59 µs, 0/750 reine Laufzeit- und 2/750 absolute Deadline-Überschreitungen unter paralleler Build-Last. 12 ausgerichtete TalkBoxen wiesen Lastspitzen im LPC-Fenster auf. Die Cloud-Messung trennt keinen vollständigen Windows-Callback von Betriebssystemeffekten. | INCONCLUSIVE für Echtzeitfreigabe |
| R12 Build, Abhängigkeits-/Lizenznachweis und Paket | Reproduzierbare Quellen und installierbares autorisiertes Windows-FULL-Artefakt. | Linux-Fixture-Fail F08 und Pin-Lücke T03. P01 nach Quellenprüfung offen. GitHub-Job-Status am Zielcommit überprüft: Windows-Build und öffentlicher Testschritt grün, kombinierter Tester-/Validator-Schritt Exit 1, Seal/Upload und nachgelagerte Seal-Gate übersprungen. Einzelresultate und EXE-/PE-Hashes wurden nicht aus Job-Rohlogs bestätigt. | FAIL für Paketreife |
| R13 DAW, ASIO und Hörfreigabe | Studio Pro unter Windows x64, Profile, Host-Export, Projekt-Reload, lizenzierte Musik, Klang- und Bedienungsfreigabe. | Kein Studio-Pro-/ASIO-Executor, keine autorisierte exakte Windows-PE und keine für dieses Produkt festgelegten realen Musikfixtures in der Cloud. Automatisierte X11- und PCM-Proben liegen vor. | NOT RUN |

Der öffentlich sichtbare CI-Job für Windows wurde separat geprüft. Der fehlgeschlagene Schritt ist der kombinierte Tester-/Validator-Schritt (Nr. 10), nicht die nachgelagerte Seal-Release-Schranke (Nr. 13, übersprungen). Die GitHub-Seite meldet Exit 1 ohne den vollständigen Testerbericht. [Windows-Job 145812695182](https://github.com/challanger2000/125A-RetroRack/actions/runs/47564380570/job/145812695182)

## Belege und Reproduktion

Das Begleitarchiv enthält die vollständigen Testprotokolle samt Exitstatus, den SDK-Validatorlauf, ausgeführte Gegenproben als Quelltexte, die Detailberichte zu DSP und GUI sowie Datei-/Funktionsinventar. Kein Plugin-Binary ist Teil des Belegarchivs. Die Dokumente darin nennen lokale Pfade relativ zu dieser Cloud-Ausführung.

Portabler Baseline-Build vom gepinnten Produktcheckout:

```bash
cmake -S MDA-RetroRack -B /tmp/mda-core -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build /tmp/mda-core --parallel 3
ctest --test-dir /tmp/mda-core --parallel 3 --timeout 120 --no-tests=error --output-on-failure
```

Der dokumentierte Linux-Fixture-Build verwendet `-DMDA_LOCAL_HOST_FIXTURE=ON -DMDA_BUILD_PLUGIN=ON -DMDA_BUILD_HOST_TESTS=ON -DMDA_BUILD_GUI_AUDIT=ON` und das gepinnte JUCE. Die diagnostische Abweichung beschränkt sich auf das in F08 beschriebene Makro im CMake-Build-Output. Der öffentliche Testhost lädt die Bundle-Datei `Contents/x86_64-linux/125A MDA RetroRack.so`. Das Protokoll `status.tsv` zählt **29/29 öffentliche Testhost-Modi und 4/4 Shared-Code-GUI-Modi** erfolgreich. Die 29 Host-Modi schließen zwei zusätzliche Linux-Ausführungen für CRC und X11-Editor ein. Gegenproben mit Ergebnis FAIL sind getrennt protokolliert. Der eigenständig gebaute Steinberg-Validator erhielt den Bundle-Ordner und meldete Exit 0, 47 PASS, 0 FAIL.

## Abschlussurteil nach Auditvertrag

- **Quellprüfung: PARTIAL.** Git-Baum und Funktionsinventar liegen vor. Die manuelle Vollabdeckung aller Funktionen, Testassertionen und verbindlichen Engineering-Dokumente ist nicht nachgewiesen. Separate DSP- und GUI-Prüfpässe sind dokumentiert.
- **Automatisierte Funktionsprüfung: FAIL für die in F01–F07 belegten Anforderungen.** Linux-Fixture unverändert FAIL, diagnostischer Build erfolgreich. Alle ausgeführten Baseline-Modi wurden protokolliert. Originaltreue und Runtime-Abdeckung außerhalb der benannten Szenen bleiben offen.
- **Validator: PASS 47/47 im diagnostischen Linux-Build.** Eigenständige Verifikation des Windows-Validators und des 125A Plugin Testers auf dem geprüften PE: NOT RUN.
- **DAW/Hardware/Hören: NOT RUN.** Erforderlich sind u. a. native Windows-Dateidialoge, Save und Reopen bei laufender Automation, Studio-Pro-Offline-/Realtime-Vergleich, ASIO-Deadlineprüfung und pegelabgeglichene Hörtests mit freigegebenem Material.
- **Freigabe: NO-GO.** Die bestätigten Fehler erlauben keine Freigabe, und die offenen Gates verhindern die Einstufung als abgeschlossener FULL AUDIT. Bei den DSP-Befunden gelten Originaltreue und gezielte Gegenproben als Voraussetzung für eine Korrekturentscheidung.

Es wurden keine Produktdateien geändert und keine Ergebnisse veröffentlicht. Der einzige neue Pfad im Audit-Checkout ist dieser Bericht.
