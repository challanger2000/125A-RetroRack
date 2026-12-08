# 125A MDA RetroRack V0.1.0 · Unabhängiger Audit

**Prüfcommit:** `ad2822fa40d709338bf5c4b29f583596589fd7f0` aus `develop/mda-v0.1.0` in `challanger2000/125A-RetroRack`.

**Freigabeurteil: NO-GO. Auditstatus: PARTIAL / NOT VERIFIED.** Die native QA auf eigener Windows-Hardware, Studio Pro/ASIO, Hörprüfung mit freigegebenem Material und Installation des autorisierten Endpakets waren in dieser Linux-Instanz nicht durchführbar. Die Ergebnisse begrenzen sich auf definierte Testszenen und beobachtete CI-Metadaten.

## Prüfgrundlage

- Auftrag und Handoff vom angegebenen SHA. Der Handoff beginnt mit einem historischen W22-Pin und endet mit späteren Ständen. Maßgeblich für diese Prüfung ist der vom Nutzer angegebene Commit.
- Engineering `3ddf6bda8e480c885a75ff7604405646dcbac69f`, unverändert seit dem ersten Codex-Audit. START-HERE und der vollständige Audit Completion Contract wurden am selben Pin gelesen. Einschlägige Anforderungen aus Release QA, Realtime QA, Audio Fixture Policy und Professional Plugin Behavior gelten weiter. Eine vollständige manuelle Lesequittung aller aktuellen Produktions-, Test-, Framework- und Engineering-Dateien liegt nicht vor.
- Vorgängerbefunde und ursprüngliche Gegenproben: `776b2d0`, separate Belege im Commit `fb9313d`. Dieses Audit übernimmt keine historischen PASS-Werte.
- Ziel sind 35 FX einschließlich Signalquellen und Analyzer, Windows x64 VST3, 44,1–96 kHz. Fehlende 192-kHz-Unterstützung ist erwartetes Verhalten. Die zwölf gleichzeitig aktiven TalkBox-Stufen dienen ausschließlich als Belastungsdiagnose.
- Tatsächlich verfügbare Ausführung: Debian x86-64, GCC 14.2, JUCE `dabd5ad13cd869cba41046947fffc8e5ce5cd662`, Xvfb und Steinberg SDK `3cdf9ca5d1f5b1b21e0a86832aa4abe55607bd96`. Eigenständige Windows-PE, DAW, ASIO und lizenzierte Referenzmusik lagen hier nicht vor.
- W27-Checkout `5d00c64754f0e6cea4cbd099a9644f3bf4410d3c` gegen den Prüfcommit verglichen. Einziger Git-Dateiunterschied ist der Workflow. GitHub zeigt erfolgreiche Windows-Kompilierung, öffentlichen VST3-Testschritt, Dependency- und SDK-Stream-Schritte. Der kombinierte Tester/Validator-Schritt war rot, Seal/Upload wurden übersprungen. Einzelresultate und Rohwarnungen stammen aus dem dokumentierten Windows-Bericht und zählen nicht als eigene Ausführung. 192 kHz wird auch angesichts des roten Jobs nicht als Produktfehler gewertet. [W27-Job](https://github.com/challanger2000/125A-RetroRack/actions/runs/47991709937/job/147225267409)

## Inventar und Prüfketten

Der Git-Baum aller 477 versionierten MDA-Dateien (plus MDA-Workflow), Dateilisten und automatisch erfasste Funktionen liegen bei. Ctags ist ein Navigationsindex. Die automatische Liste erfasst Makros, generierten JUCE-Wrapper und einige Lambda-Pfade nur eingeschränkt. E-MU, MIDI-Instrumente und Linux-Auslieferung liegen außerhalb des Umfangs. Der lokale Linux-Fixture-Pfad prüft das öffentliche VST3-ABI und wird separat ausgewiesen.

| Oberfläche | Pfad und Prüforakel |
| --- | --- |
| Factory, Bus und Parameteridentität | CMake → `PatchVst3.cmake`/JUCE → Factory/Component/Controller. Klassen-ID, Parameter-ID, Stereo-Float32, Setup und Lifecycle über Host prüfen. |
| 35 Effektpfade | `Catalog` → `RackKernel` → `src/Rack*DSP.hpp` und `research/portable-pilot/`. Unabhängiges PCM, Partition, Originalreferenz, Wet-Engagement und Sentinel-Ausgabewerte. |
| Hostautomation | Wrapper/ProcessContext → `AutomationBlock`, `Curve`, `Stages`, `AudioCallbackOwner`, `ParameterBank` → `Processor`. Feed, Zeitpunkte, Budget, Controller-Cache und Rollback. |
| Rack und Pegel | `Processor::renderEffect`, Reihenfolge und Bankidentität, Sample-Rampen, Master Mix, Trim, Meter und DSP-Fallback. Nichtvertauschbare Effekte zur Ordnungsprüfung. |
| Aufnahmen/Zustand | `ProjectStream`, `ProjectRecallOrder`, `ProjectCaptureMailbox`, `ProjectPcmRecords`, `SetterHistory`, `LooplexAdapter`, `BeatBoxCapture`. Kohärenz, CRC, Stream, Aufnahmen, aktuelle/neue Zustände. |
| GUI und Dateien | `Editor.cpp`, `RackPresetFile.hpp`, `RackFileTransaction.hpp`, JUCE-Bedienelemente, Texte, Parameter, Resize, Rack-Befehle, Save/Load. Erwartete Dateiziele, unveränderte Bytes bei Ablehnung und verifizierte Signalwirkung. |
| Build und Paket | CMake, JUCE-Pin, Logo, GitHub-Workflow, Dependency-Notice-Inventar, Lizenz- und Windows-Runtime-Nachweis. |

Die 35 DSP-IDs nach Katalog sind Overdrive, RingMod, Envelope, Transient, Image, Limiter, DeEsser, Round Pan, Bandisto, Loudness, SubSynth, Stereo, Splitter, Delay, Thru-Zero, DubDelay, MultiBand, Ambience, RePsycho!, Detune, Tracker, Vocoder, Combo, Leslie, Shepard, Dither, VocInput, TalkBox, TestTone, Degrade, BeatBox, SpecMeter, Looplex, Dynamics und RezFilter. Die 211 sichtbaren Effektparameter folgen diesen Katalog-Lanes, der Modultoggle liegt separat je Bank. SpecMeter ist ein Analyzer. Master Mix, Host Bypass und Trim sind global.

## Bestätigte Befunde und Praxisrelevanz

### A01 · Mittel · Rack-Save kann eine nach der Dateiauswahl erzeugte Datei ersetzen

Eine neue `song.mdarack` ist bei der Auswahl noch nicht vorhanden. Nach verifiziertem Schreiben und Lesen der temporären Rack-Datei erzeugt ein zweiter Writer denselben Zielpfad. Die echte JUCE-Transaktion liefert dennoch Erfolg und ersetzt die fremden Bytes durch das Rack. Erwartet ist in diesem Fall ein Konflikt mit Erhalt der zwischenzeitlich entstandenen Datei. Reproduktion mit `gui/gui-independent.cpp save-race`. Die Gegenprobe setzt den zweiten Write deterministisch an der Commit-Grenze. Sie misst keinen konkreten Windows-Scheduling-Ablauf.

`Editor.cpp::choose` übergibt den gewählten Pfad ohne eine Erstellungs-/Überschreibregel. `RackPresetFile.hpp::RackFileTransaction::commit` verwendet stets `overwriteTargetFileWithTemporary`. Im Alltag betrifft das insbesondere konkurrierende Sessions oder synchronisierte Ordner. Der historische Fremdendungsfehler ist davon verschieden und fällt in der neuen Dialoggegenprobe korrekt aus. Abhilfe: atomarer Create-only-Commit für neue Dateien und expliziter Replace-Pfad für bestätigte Ziele. Konflikt und erfolgreicher Retry sollten separat gegen die native Plattform-API getestet werden.

### A02 · Niedrig · Verweise in den paketierten Dritthinweisen führen ins Leere

Die als Teil des privaten Pakets vorgesehene `THIRD-PARTY-NOTICES.md` verlinkt auf den Repository-Pfad `../research/portable-pilot/LICENSE-mda.txt` und auf `UPSTREAM-RESEARCH.md`. Diese Pfade legt der Seal-Workflow im Paket nicht an. `LICENSE-mda.txt` liegt dort als Geschwisterdatei, die Herkunftsdokumentation fehlt an der referenzierten Stelle. Erwartet sind innerhalb des Pakets auflösbare Verweise. Relevant für Herkunftsnachweis und Support, ohne Auswirkungen auf Audio. Korrektur: eine Paketfassung mit den tatsächlichen relativen Pfaden und einen Linkauflösungstest am Staging-Baum.

## Testsystem

- Der Release-Oracle `test_all_kernels` hat 980 Szenen. Eine separat kompilierte Kopie ohne Ausgabeschreiben wurde in 980/980 Fällen abgelehnt. Eine zweite, reine Dry-Kopie bestand 980/980. Der Test erfüllt seinen Finitheits- und Schreibauftrag. Einen audiblen Effekt oder richtige Kennlinien weisen andere Orakel nach. `kernel-oracle-no-write.log` und `kernel-oracle-dry.log`.
- Der neue Timingmodus prüft die praktische Teilmatrix auch im Exitstatus. Die große Extremmatrix bleibt Diagnose. Ergebnisse auf der Linux-Cloud können Scheduler- und Buildlast enthalten.
- In den 126 registrierten Testquellen wurde keine Verwendung von C-assert als einzige Release-Prüfung gefunden. Die gezielten Negativfälle zeigen ausgeführte Orakel. Eine vollständige manuelle assertion-by-assertion-Qualifikation aller Tests wird dadurch nicht ersetzt.
- Die Windowspaket-Prüfungen arbeiten mit synthetischen Archiven und den gepinnten Lizenzbytes. Ein positives Fixture ersetzt keinen Installationslauf des autorisierten Bundles.
- **A03 · Mittel (Paketprüfsystem) · Klassenidentität im VST3-Manifest.** Die Paketprobe verändert nur das Manifest einer real erzeugten Linux-Fixture. Die exakte Prüfimplementierung verwirft falsche Version und doppelte CID, akzeptiert aber eine andere eindeutig formatierte CID sowie eine zusätzliche dritte Klasse. Der Factory-Test erwartet genau zwei Klassen. Ein Paket mit diesem Widerspruch kann die statische Prüfstufe bestehen. Kein fehlerhaftes ausgeliefertes Windows-Paket beobachtet. Die Auslieferungsprüfung sollte die genaue Klassenliste, IDs und Kategorien gegen die Factory derselben signierten bzw. gehashten Moduldatei abgleichen. Reproduktion `gui/moduleinfo-oracle.py`.
- **Feinmessung SubSynth.** Bei 88,2 kHz wurde in einer stationären Szene in jeder von drei alternativen Partitionen je eine Abweichung von 3,638e−12 FS gegenüber dem Referenzblockplan nachgewiesen. Der unabhängige Gegenlauf ordnet sie der historischen blocklokalen Schwellenbereinigung des Filters zu. Das entspricht keinem praktisch hörbaren Produktfehler und ist kein Anlass, den Originalalgorithmus zu ändern.

## Portable und unabhängige Zusatzprüfungen

- **126/126 CTests** in 88,13 s, GCC Release, kein FAIL oder SKIP. Der Lauf umfasst unter anderem 35 Effektkerne, vier Standardraten, Sampleautomation, Projekt- und PCM-Wire, Rackdatei-Transaktion, Recorder, Modulations- und Grenzfälle sowie paarweise Signalpfade.
- **5/5 gezielte ASan-/UBSan-/Float-/Leak-Prüfungen**. ProjectStream, RackFileTransaction, AudioCallbackOwner, BeatBoxDynamics, TestToneLiveControls. Keine Sanitizer-Diagnose auf den ausgeführten Pfaden. ThreadSanitizer, volle Produktmatrix und reale native Threadplanung sind dadurch nicht qualifiziert.
- **DSP-Rückprüfung gegen Altstand:** 48 unabhängige, hörbar angeregte Szenen für Degrade, RePsycho!, Leslie und DubDelay über je vier Raten und unterschiedliche Blockpläne bestehen am Kandidaten. Der Altstand scheitert in 48/48, die Gleich-Partition-Kontrolle bleibt gültig. BeatBox-Stereo-Thru/Dynamics und RingMod-Kanaltrennung bestehen 8/8 am Kandidat und scheitern 8/8 am Altstand. Einzelmessungen und Stimuli liegen in `dsp/`.
- **Originalextrakte:** 34 Effekte × vier Raten × zwei Szenen, 177/272 bitidentisch, alle geschriebenen Werte endlich. Looplex wurde separat gegen seine Originalreferenz geprüft. Verbleibende Unterschiede verlangen eine funktions- und einstellungsbezogene Einordnung, etwa beabsichtigte Partitionsstabilität. Ein eigener metergestützter und pegelabgeglichener Hörtest der gesamten Suite fehlt.
- **Instanzisolation und Zwischenraten:** Je 22.400 Blockvergleiche und null erfasste gewöhnliche `new/new[]` für die 35 Kernel bei den vier Standardraten sowie separat bei 44.101/50.000/64.000/95.999 Hz. Identische Eingabe blieb bei interleavter Verarbeitung identisch, eine andere Instanz erhielt abweichende Eingaben. Das Protokoll enthält separate 96-kHz-Paced-Diagnosen. Absolute Deadline-Verfehlungen mit gleichzeitigem Cloud-Build werden nicht als ASIO-Fehler gewertet.
- **Paket-/Pin-Prüfung:** sauberer JUCE-Pin akzeptiert, falscher, getrackt geänderter und ungetrackt ergänzter Checkout abgelehnt. 366 Notice-Dateien byteverifiziert, davon 355 HarfBuzz-Pfade. Paket/Notice/Report-Orakel mit Positiv- und Negativfällen. Die Buildkonfiguration des getesteten Windows-Workflows übergibt die autorisierte Branding-Quelle nicht. Ein privates Testbundle kann laut Vertrag ohne Logo akzeptiert werden. Der Freigabenachweis für das vollständige Markenpaket und die Lizenzberechtigung bleibt offen.

## Öffentliche VST3- und GUI-Gegenproben

Das öffentliche Linux-VST3-Modul wurde aus ad2822fa ohne Änderung am generierten Wrapper gebaut. Der frühere Konflikt mit dem Xlib-Makro `Status` tritt nach Umbenennung in `StreamStatus` nicht mehr auf. SHA-256 `9686360d4804585d32e82869244cd311efc039ad8b6bbd162acfa91700de57b6`.

| Kritischer Vertrag | Belege und Status |
| --- | --- |
| Factory/ABI | Separat gebauter Steinberg Validator 3.8.1: **47/47** für das Linux-Modul, einschließlich anwendbarer Factory-/Bus-/Parameterprüfungen. Nicht unterstützte Float64-Pfade meldet der Validator getrennt. Das Windows-Modul wurde nicht selbst ausgeführt. |
| DSP- und Exportpartition | Alte Degrade-Stille, RePsycho-Retrigger und Leslie-/DubDelay-Partition: 24/24 scoped öffentliche VST3-Fälle mit Nichtnull- und Vergleichskontrollen. Die Testsignale sind synthetisch. SubSynth-Rest siehe oben. |
| Originaltreue | Separat gebautes offizielles Steinberg-Modul, 30 FX × vier Raten: 38/120 exakt, 26 weitere bis 1e−6 FS, 56 darüber, 0 ungültige Samples. VST2-Ursprungsvariante, Initialization und beabsichtigte Stabilitätskorrekturen begrenzen den Vergleich. Die übrigen fünf FX und unterschiedliche Default-/Preset-Gesetze brauchen jeweils passende Referenzen. Status INCONCLUSIVE für vollständige Klangtreue. |
| Reihenfolge und zwei Prozessmodi | 24 unabhängige Kombinationen mit sechs Raten inklusive 50/64 kHz, Echtzeit-/Offline-Modus und zwei Effektreihenfolgen. Alle 3.072 Stereo-Frames stimmen mit analytischem signierten Wurzel-/Gain-Pfad überein. Gespeicherte IDs und Reihenfolge exakt. Eine vertauschte Reihenfolge ergab erwartungsgemäß links 0,533484 statt 0,948683 FS. |
| Transport und Hostautomation | Ursprünglicher unabhängiger Transport-Gegenlauf am neuen Modul: 25 PASS, 0 FAIL. Kontextlose Flush-/Audioaufrufe und verworfener STOP behalten nun den Sollzustand. Expliziter STOP und Lifecycle-Stop erlauben den analytisch erwarteten Gain-Wechsel. Sampleoffset und Gruppenisolation zusätzlich im öffentlichen Repo-Host geprüft. |
| Modulbypass/Master/Trim | Ursprünglicher RingMod-Bypass-Gegenlauf 4/4 Raten mit 1.024 exakt gleichen Wiedereintrittswörtern je Rate. Master/Trim und Fallback in den getrennten Repo-Modi. Keine physische DAW-Automationsaufzeichnung. |
| State-/Stream-Kohärenz | Exakter früherer unabhängiger Hosttreiber: Direkt- und begrenzter Steinberg-Stream akzeptieren denselben 144-Byte-Zustand und rendern +10 dB. Zwei Saves bei kontrolliert parallel laufender normaler Parameterqueue liefern jeweils kohärente 144 Byte. Gemischte Looplex-/BeatBox-/Limiter-History-Zustände liefern bei vier Raten genau 83.430 Byte vor/nach Playback. Je Rate 640 Stereo-Frames mit max. 2,73e−9 FS Fehler. Doppelte Bank trotz neu berechnetem CRC zurückgewiesen. |
| GUI und Presets | Sechs unabhängige echte X11-Dialogfälle einschließlich frischem Save, bestätigtem Overwrite, Fremdendung, Fehler-Rollback und Restore. Die alte Überschreibung nach Endungsumschreibung ist in der Gegenprobe korrigiert. Der separate Save-Race A01 bleibt FAIL. VST3-X11-Editor mit 20 Lifecycle-/Resize-Zyklen bei 1.250 Stereo-Callbacks. Windows-HWND/DPI und Studio Pro NOT RUN. |
| Praktische Callback-Zeit | Ungestaktete öffentliche Diagnostik 43.000 Aufrufe, 44 Deadline-Misses in der gesamten Diagnose, **0/15.500** in den 31 praktischen Profilen. Paket, Plattform, OS-Last und ASIO sind davon getrennt. 32 gleichphasige TalkBoxes überschritten im getakteten Kernel-Stresstest alle 30 vorhergesagten gemeinsamen LPC-Fenster. Dieser Aufbau begründet keine Optimierungsforderung für den musikalischen Betrieb. |
| Installation und Lizenz | Kanonisches Staging bestanden. A02/A03 und fehlendes autorisiertes Installationsartefakt bleiben offen. Clean Windows, tatsächliche Paketprüfung und Lizenzentitlement NOT RUN. |

### Vollständigkeit des lokalen Testlaufs

Sämtliche **31 unter Linux angebotenen W27-Hostmodi**, alle **6 Shared-Code-GUI-Modi** sowie der zusätzliche Linux-Modus `editor` waren erfolgreich. Der erste skriptgesteuerte Aufruf von `native-editor` ist im Protokoll festgehalten. Der Modus ist auf Windows beschränkt, der Linux-Testhost antwortete mit »unknown host test mode«. Anschließend lief der vorgesehene Modus `editor` erfolgreich, also insgesamt 32 grüne lokale Hostläufe einschließlich der X11-Entsprechung. Der öffentliche Host bestätigt 451 Parameter und in der Factory-Szene sechs gültige sowie 21 zurückgewiesene Grenzaufrufe. Der Shared-Code-Nachlauf prüfte eigenständig alle 211 Ctrl-Resets auf den exakten Wert und ein geschlossenes Gestenpaar. Die drei unabhängigen finalen GUI-Programmeingänge liefern Exit 0 für Bedienung und Dialog, Exit 1 für den gezielt reproduzierten A01.

Alle Einzelresultate und Exitcodes stehen in `logs/results/`, `logs/editor-x11-status.tsv`, `gui/final-status.tsv`, den DSP- und Sanitizer-Protokollen. Der separate W27-Metadatenbeleg enthält ausschließlich beobachtete Jobschritte und die Source-Differenz.

## Reproduktion

Vom gepinnten Check-out aus:

```bash
cmake -S MDA-RetroRack -B /tmp/mda-ad2822-core -DCMAKE_BUILD_TYPE=Release
cmake --build /tmp/mda-ad2822-core --parallel 3
ctest --test-dir /tmp/mda-ad2822-core --parallel 3 --timeout 150 --output-on-failure --no-tests=error
```

Die lokale ABI-Fixture verwendet außerdem `-DMDA_LOCAL_HOST_FIXTURE=ON -DMDA_BUILD_PLUGIN=ON -DMDA_BUILD_HOST_TESTS=ON -DMDA_BUILD_GUI_AUDIT=ON -DBUILD_TESTING=OFF` und `-DMDA_JUCE_SOURCE=<gepinntes JUCE>`. Build-Ziele sind `MdaRetroRack_VST3 mda_vst3_host mda_gui_audit`. Der Linux-Host erwartet den Datei-Pfad der Shared Library, der Validator erhält den Bundle-Pfad. Für die X11-Prüfung DISPLAY auf einen isolierten X-Server setzen und `editor` separat ausführen. Die Pfade in `probes/run.sh` sind die Ausführungsorte dieser Cloud und bei anderer Installation anzupassen. Die eigenständige GUI-Probe wird mit den CMake-Release-Flags an das Shared-Code-Auditziel gelinkt. Details zu Paketprüfung und GUI sowie zu allen portablen DSP-Gegenproben stehen in [GUI-Belegen](gui/evidence.md) und [DSP-Belegen](dsp/EVIDENCE.md).

## Abschluss nach Auditvertrag

| Gate | Urteil |
| --- | --- |
| Vollständige manuelle Quellprüfung | PARTIAL. Gesamtes Datei-/Funktionsinventar vorhanden. Transitive Implementierungen, Testassertionen und relevante Anforderungen noch ohne lückenlose manuelle Zuordnung. |
| Automatisierte Funktionsprüfung | Alte Hauptbefunde in den gezielten Szenen korrigiert. A01 bleibt reproduzierbar, A03 ist eine bestätigte Abdeckungslücke, die vollständige Klangtreue bleibt INCONCLUSIVE. |
| Offizieller Validator und 125A Tester | Eigener Linux-Validator PASS 47/47. Eigenständiges Windows-Tester-Replay NOT RUN. |
| Tatsächliche DAW-, ASIO-, OS-GUI- und Hörprüfung | NOT RUN. Benötigt autorisiertes Windows-x64-Bundle, Studio Pro, ASIO und freigegebenes Musikmaterial für die reproduzierbare Freigabe. |
| Zielarchiv und Veröffentlichung | NO-GO, da die oben genannten Freigabebelege fehlen und der Dateikonflikt reproduziert ist. Das Produkt bleibt auf dem vorgegebenen Quellstand. |

Der Audit-Branch enthält ausschließlich Berichte, textuelle Protokolle, Inventare und separate Prüfquellen.
