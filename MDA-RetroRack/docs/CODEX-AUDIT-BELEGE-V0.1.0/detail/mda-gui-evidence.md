# MDA RetroRack V0.1.0 GUI und Paketierung

Ziel ist `776b2d07c5e2535d89b4dc5ad6a4e414674c4aff`. Der Checkout ist getrennt vom vorhandenen main-Arbeitsbaum. Engineering `3ddf6bda8e480c885a75ff7604405646dcbac69f`. Gelesen wurden START-HERE, Auditvertrag, Engineering README, GUI-, Branding-, Professional-Plugin- und Release-QA-Vorgaben sowie einschlägige Guardrail-Passagen, einschließlich des obligatorischen Ende-zu-Ende-GUI-Audits. Branding README und Master wurden separat gegen `20c4d9d2a3b37e6a8d17e693ed76d9351203c288` geprüft. Der SVG-SHA-256 stimmt mit CMake überein.

## Befunde

### Speichern kann das bestätigte Ziel nachträglich wechseln

Schweregrad hoch bei überschriebenen Nutzerdaten. `Editor::choose(true)` übergibt `warnAboutOverwriting` für den vom Dialog gewählten Pfad. Nach Rückgabe schreibt es in `path.withFileExtension("mdarack")` (Editor.cpp 220–245). Die plattformunabhängige JUCE-Fallback-Implementierung prüft `getSelectedFile(0).exists()` in `FileChooserDialogBox::okButtonPressed`; der Windows-Dialog verwendet `FOS_OVERWRITEPROMPT` bzw. `OFN_OVERWRITEPROMPT` für seinen finalen ausgewählten Pfad. Aus `song.txt` kann die Produktlogik nach der Bestätigung `song.mdarack` machen. Wenn nur die zweite Datei existiert, ist das effektive Schreibziel durch die vorherige Bestätigung nicht abgedeckt. Im Entwicklungsbaum gibt es keine Bestätigung oder Namensablehnung zwischen der Pfadumschreibung und `replaceWithData`. Test muss den realen Dialog-Callback einbeziehen. Vergleichsfälle sind Auswahl eines existierenden, korrekt endenden Namens mit Abbruch, Auswahl eines neuen Namens mit Fremdendung bei bereits existierendem Ziel und Auswahl eines neuen korrekten Zielpfads. Empfehlung: Endung und endgültigen Namen vor der Übernahme festlegen und genau diesen Namen bestätigen, oder eindeutige Fremdendungen ablehnen. Assistenten-Gegenprobe `mda-gui-independent.cpp file` ist separat vom Produkt.

### Build-Pin akzeptiert geänderte JUCE-Quelldateien

Schweregrad mittel für lokale Reproduzierbarkeit. `CMakeLists.txt` 49–60 prüft HEAD. `src/plugin/PatchVst3.cmake` 4–5 liest die tatsächliche Wrapper-Datei. Der exakte CMake-Funktionskörper wurde aus dem Produkt extrahiert und in einem isolierten JUCE-Checkout ausgeführt. Saubere Quelle und korrekter Commit: Exit 0. Falscher Commit: Exit 1, Meldung `Expected checkout`. Korrekte HEAD-Revision mit einem zusätzlich angehängten Testkommentar im getrackten Wrapper: Exit 0. Der private Arbeitsbaum der Abhängigkeit ist die mutierte Variable, der Produktcode bleibt unverändert. CI checkt üblicherweise einen frischen Dependency-Baum aus; kein Beleg für ein bereits abweichendes veröffentlichtes Binary. Empfehlung: Getrackte Arbeitskopie oder konkrete kritische Blobs zusätzlich prüfen und einen Dirty-Pin-Negativtest aufnehmen. Reproduktion `python3 /workspace/scratch/mda-gui-build-pin.py`, Exit 1 bedeutet hier, dass die Gegenprobe die Lücke reproduziert.

### P-MDA-01 auf dem geprüften Stand weiterhin vorhanden

Der Windows-Workflow `.github/workflows/mda-native.yml` 43–49 konfiguriert ohne `MDA_BRANDING_SOURCE`; Logo-Staging in `CMakeLists.txt` 79–90 setzt den Parameter voraus. Seal-Schritte 109–125 kopieren Bundle, QA-Bericht, allgemeine Dritthinweise und MDA MIT-Lizenz. Die VST3-SDK-MIT-Lizenz mit Steinberg-Copyright und die exakten einschlägigen JUCE-/integrierten Abhängigkeitshinweise sind dort nicht enthalten. Die bestehende Third-Party-Notices-Datei verweist auf MIT, ersetzt den MIT-Lizenztext samt Copyright aber nicht. JUCE-8-Lizenzpfad/kommerzieller Berechtigungsnachweis, clean-machine Installation und tatsächliches unterstütztes Windows-Paket: NOT VERIFIED. Die Codepfade des Pakets sind reproduzierbar lesbar, keine neue ZIP oder Veröffentlichung. Empfehlung: autorisierte Branding-Quelle samt verifiziertem Master einbinden, exakte Lizenz-/Copyright-Dateien stagen, jede erwartete Datei im finalen Paket per Hash prüfen, Produkt- und Release-Autorisierung separat bewahren.

## GUI-Inventar und Prüfketten

| Oberfläche | Auslöser, Produktionspfad und unabhängige Erwartung | Abdeckung und Restlücke |
| --- | --- | --- |
| 35 Effekte, 211 Effekt-Slider | `Row::Row` bindet `mda-param-(2+14*bank+k)` an `Control::onValueChange` → `Processor::editParameter` → `ParameterBank` → DSP k → Konfiguration/Recall; `Timer` liest den Bankwert zurück. Der echte Default von Ctrl+Linksklick muss unabhängig vom .1-%-Anzeigeraster exakt gelten. | Eingebauter Mapping-Test zwei Werte, alle anderen Bankwerte unverändert; echte OnValueChange, kein Host, kein Klang- oder MIDI-Nachweis. Eigener Test prüft synthetisches MouseDown und Ereignispaar pro Slider. Ziehen/Wheel/Fokus/Tastatur, reale Hostautomation/Semantik, visuelle Lesbarkeit, DAW-Recall je Spur bleiben offen. |
| Parametereingabefeld | JUCE Label-Commit → `Control::getValueFromText` → vollständiger Percent-Parser (oder eigener dB/Mute-Parser für Trim) → Slider, Host-Gesten und Bank; ungültig muss Referenzstand erhalten. | Vorhandener A02 testet fünf ungültige Konstrukte an zwei Lanes und vier an Trim. Keine echte OS-Eingabe, Gebietsschema, Textdarstellung oder gemessener Audio-Folgeeffekt in diesen Fällen. |
| Add Effect | Button → asynchrones Popup der 35 Katalogtypen mit `SafePointer` und Epoch → `Processor::add` → neuer Graph und reservierter Bankplatz → Liste und Host-Parameterinfo. Fehler muss die Kette erhalten und erklären. | Direktes `add` in GUI-Audit und denial-Suite; Menüauswahl und sichtbarer Fehlertext darüber offen. 32 Bankreservierungen bleiben über Remove/Recall erhalten. Dokumentiert als Schutz alter Hostautomation; kann eine leere Kette trotzdem für weitere Adds sperren. |
| Up / Down / Remove | Feste Row-Bank-ID plus Epoch → `move`/`remove` → `publish`, Timer-Neuaufbau. An den Grenzen deaktiviert, keine Umnummerierung, entfernte Zeile verschwindet. | Eigener Component-Probe ruft reale Callbacks ohne OS-Hit-Zustellung auf; exakter Audiowirkungsnachweis bei nichtvertauschbaren DSP und Automation während des Umbaus separat offen. |
| Modul- und Host-Bypass | Toggle → Host-Edit-Geste → `parameterIndex(bank,13)` bzw. `bypassIndex` → Wet-Rampe / kompletter Dry, `sync` spiegelt aktuellen Wert. | Direkter Row-Handler geprüft; End-to-end native Processing-Tests getrennt. Visuelle OS- und aufgezeichnete Hostgesten bleiben offen. |
| Master Mix, Output Trim | Globaler Slider → Master-/Trim-Lane → Mix mit Dry bzw. Gain/Mute → OutputPeak. Echter Default = Unity; Trim zeigt dB/Mute. | Host/portable DSP separat. GUI-Eingabe bei gerundeten dB-Werten, sichtbare Automation über mehrere Instanzen und reale DAW nicht verifiziert. |
| Output-Anzeige und Warnung quittieren | `OutputPeak::observe` nach Callback → Timer-Text, OVER (oder INVALID) → Klick quittiert Warnbits ohne Clipping/Limiter. | Eigener Probe überprüft ungekappte 1.25/-1.5 FS, 3.5 dBFS und Warnungsreset. INVALID unter echtem Host und Farbe/Lesbarkeit offen. |
| Save/Load Rack und Fehlerbeschriftung | Async FileChooser → Projektserializer/Load-Preset-Ticket → Datei/Graph. Preset bewahrt Editorgröße; Projekt stellt sie her; Stale/ungültig muss vorhandenen Zustand schützen. | Vorhandener Test interleavt echte Prozessormethoden und PCM, ruft FileChooser jedoch nicht. Eigener Save-Dialog-Test adressiert umgeschriebene Dateiendung. Load-Dialog unter Windows/DAW, konkurrierende native Dateioperationen und Fehlermeldungen offen. |
| SpecMeter und DSP-Fehler | `renderEffect` veröffentlicht pro Stereo-Kanal je 13 FFT-Bänder; Timer/Row malt farbige Balken; fehlerhaftes DSP bleibt trocken und erhält Warnsuffix. | Vorhandener Prüfer sieht 26 Werte, PCM und Hold bei Bypass. Kein GUI-Pixel-/Bandlabelorakel und kein gemessener nativer DSP-Fehler mit Statusanzeige. |
| Scrollen, Zoom, Lebenszyklus, Logos | Viewport und live Canvas-Transformation, `resized` → Control-Epoch und Width im Projekt. Resize-Ecke, Reopen, DPI. `Canvas` liest SVG relativ zum geladenen Modul. | Eigener JUCE-Geometrieprobe für 552/920/1380 px, 3 echte transformierte Ziele, Reopen und Preset-Breite. Linux VST3-Attach separate Fixture, Windows-DAW/DPI/physische Zeigerauswahl offen. CMake-Logo-Pin nachgewiesen; vollständiges gerendertes Windows-Bundle offen. |

## Testadequanz

- `tests/audit_gui_controls.cpp` 75–201 setzt explizite Erfolgskriterien für exakte Default-Werte, Gesten, Speicherbytes, strikte Eingabe, vier korrigierte Bezeichnungen und synthetisch kontrollierte Preset-Reservierungsreihenfolge. Das Recall-Orakel misst Stereo-PCM analytisch. Die GUI-Ticket-Sequenz wird im Test rekonstruiert. Ein geänderter `Editor::choose`, der das Ticket wieder nach dem Lesen reserviert, könnte deshalb das Grün behalten. Künftiger Regressionstest muss den echten FileChooser-/Datei-I/O-Callback mit einem kontrollierten Rendezvous auslösen.
- Die Modusauswahl bei 353–370 verwendet getrennte Exitcodes für Harness- und Produktfehler. `controlMapping` 205–236 fragt `isVisible()` und Sender-Notification ab. Eine außerhalb des nutzbaren Viewports platzierte Komponente bleibt sichtbar im JUCE-Sinne und löst durch direkte Methode Änderungen aus. Der Existenz-/Banktest darf daher nicht als physische Zugänglichkeit oder Kontrolle des ganzen GUI-Produkts gezählt werden.
- `meterPublication` 237–287 prüft tatsächliche DSP-Transparenz sowie gezielte Negativkontrollen Null, vertauschte Kanäle und NaN. Es instanziiert keinen Editor. `resourceCoverage` 289–351 prüft echte Prozessorreaktion bei Budgetablehnung, unveränderte Bytes, Audio und kontrollierten Freigabepfad. Das ist keine Datei- oder Statuszeilenprüfung.
- `tests/vst3_host.cpp` 324–425 prüft 20 X11- oder zehn HWND-Fälle mit tatsächlichen Größen, Child-Lebenszyklus und paralleler Stereo-PCM-Ausgabe. Es klickt keinen Regler an. Dadurch sind GUI-Eingabepfad, Schrift/DPI, echtes DAW-Resize und die Dialogfälle unabhängige offene Ketten.
- `tests/run_independent_qa.ps1` prüft Tester-HEAD/Getracktes, SDK-HEAD, Modul-SHA, frische Verzeichnisse, Report-Identitätsfelder, gültige Positive/NaN-Negativkontrollen, zusammenhängende Ergebnisdaten und einen eng definierten WARNING-Ausnahmefall. Der allgemeine PASS-Endpfad 141 akzeptiert prinzipiell jede positive Zahl bestandener Validator-Tests mit null Fehlern, während der Private-Warning-Sonderpfad bei 126 genau 47 erwartet. Der Fall 1/0 wäre bei Status PASS und Exit 0 statisch zulässig. Keine Windows-PowerShell-Ausführung dieses Hypothesenfalls; dafür den Report-Gate-Ausdruck mit synthetischer 46/0-/1/0-Kontrolle ausführen. Status der tatsächlichen Windows-Version bleibt offen.

### Einzelinventar der Effektregler

Die Reihenfolge ist nullbasiert. Für Bank b, Regler k gilt die Folge `mda-param-(2+14*b+k)`. Der pro Modul getrennte Bypass belegt Index k=13. SpecMeter hat 26 Anzeigebalken und keinen Regler-Slot.

| Effekt | Labels in Lane-Reihenfolge |
| --- | --- |
| Overdrive | Drive, Muffle, Output |
| RingMod | Freq, Fine, Feedback |
| Envelope | Output, Attack, Release, Gain |
| Transient | Attack, Release, Output, Filter, Att Hold, Rel Hold |
| Image | Mode, S Width, S Pan, M Level, M Pan, Output |
| Limiter | Thresh, Output, Release, Attack, Knee |
| DeEsser | Thresh, Freq, HF Drive |
| Round Pan | Pan, Auto |
| Bandisto | Listen, L <> M, M <> H, L Dist, M Dist, H Dist, L Out, M Out, H Out, Mode |
| Loudness | Loudness, Output, Link |
| SubSynth | Type, Level, Tune, Dry Mix, Thresh, Release |
| Stereo | Width, Delay, Balance, Mod, Rate |
| Splitter | Mode, Freq, Freq Mode, Level, Level Mode, Envelope, Output |
| Delay | L Delay, R Delay, Feedback, Fb Tone, FX Mix, Output |
| Thru-Zero | Rate, Depth, Mix, Feedback, DepthMod |
| DubDelay | Delay, Feedback, Fb Tone, LFO Dep., LFO Rate, FX Mix, Output |
| MultiBand | Listen, L <> M, M <> H, L Comp, M Comp, H Comp, L Out, M Out, H Out, Attack, Release, Stereo Width, Process |
| Ambience | Size, HF Damp, Mix, Output |
| RePsycho! | Tune, Fine, Decay, Thresh, Hold, Mix, High Quality |
| Detune | Detune, Mix, Output, Latency |
| Tracker | Mode, Dynamics, Mix, Glide, Trnspose, Maximum, Trigger, Output |
| Vocoder | Mod In, Output, Hi Thru, Hi Band, Envelope, Filter Q, Mid Freq, Quality |
| Combo | Model, Drive, Bias, Output, Process, HPF Freq, HPF Reso |
| Leslie | Speed Mode, Lo Width, Lo Throb, Hi Width, Hi Depth, Hi Throb, X-Over, Output, Speed |
| Shepard | Mode, Rate, Output |
| Dither | Word Len, Dither, Dith Amp, DC Trim, Zoom |
| VocInput | Tracking, Pitch, Breath, S Thresh, Max Freq |
| TalkBox | Wet, Dry, Carrier, Quality |
| TestTone | Mode, Level, Channel, F1, F2, Sweep, Thru, 0dB = |
| Degrade | Headroom, Quant, Rate, PostFilt, Non-Lin, Output |
| BeatBox | Hat Thr, Hat Rate, Hat Mix, Kik Thr, Kik Trig, Kik Mix, Snr Thr, Snr Trig, Snr Mix, Dynamics, Record, Thru Mix |
| SpecMeter | Nur Anzeige und Zeilenaktionen |
| Looplex | Max Delay, Reset, Record, In Mix, In Pan, Feedback, Out Mix |
| Dynamics | Thresh, Ratio, Output, Attack, Release, Limiter, Gate Thr, Gate Att, Gate Rel, Mix |
| RezFilter | Freq, Res, Output, Env->VCF, Attack, Release, LFO->VCF, LFO Rate, Trigger, Max Freq |

### Unabhängiger Abgleich mit den ursprünglichen Bezeichnungen

`mda-gui-original-labels.py` liest aus allen 35 Original-CPP-Blobs der gepinnten MDA-Quelle `66d0536c142af567bb2fe4f547aa61379faaca00` die tatsächlichen `getParameterName`-Zweige und prüft je Datei die Blob-ID aus dem Produktmanifest. Von 211 sichtbaren Effekt-Lanes stimmen nach Entfernung abschließender Original-Leerzeichen und Doppelpunkte 204 wörtlich überein. Sieben Abweichungen sind Splitter `Freq SW → Freq Mode` und `Level SW → Level Mode`, MultiBand `Stereo → Stereo Width`, RePsycho `Quality → High Quality`, Leslie `Speed → Speed Mode`, Dither `Zoom... → Zoom` und Looplex `Max Del → Max Delay`. Die vier historischen A-MDA-08-Fehlbezeichnungen erscheinen im gepinnten Produktkatalog korrigiert. Diese Gegenprobe prüft die Quellzuordnung der Textlabels. Sie belegt keine vollständige Einheiten-, Kennlinien- oder DSP-Aktionsprüfung.

### Ausgeführte portable GUI-nahe Basisprüfungen

`ctest -V -R '^test_(parameter_text|output_trim|output_peak)$' --no-tests=error` im separaten Core-Build lief 3/3 ohne Fehler. Ausgabe: 17 ungültige und acht gültige Prozentfälle, 1000 Gain- und 801 dB-Text-Roundtrips sowie 11 gültige und 20 ungültige Trim-Syntaxfälle. OutputPeak prüfte Stereo, Vollaussteuerung, Übersteuerung, ungültige Werte, Latch, Quittierung und unveränderte PCM. Die Prüfung umfasst keine Component, keinen VST3-Controller und keine GUI-Dateidialoge.

### Reale JUCE-Komponenten in der Linux-X11-Fixture

Das unveränderte `tests/audit_gui_controls.cpp` wurde mit den Release-Flags des Audit-Ziels übersetzt und direkt gegen das unveränderte `MdaRetroRack_SharedCode`-Archiv gelinkt. Stock-Modi `findings`, `coverage`, `meter-882` und `resource` endeten jeweils mit Exit 0. Findings 18/18 ohne reproduzierten historischen GUI-Fehler, zehn Positivkontrollen, null Harness-Fehler. Mapping 35 Effekte, 211 Lanes, 422 Sollwertprüfungen, 189.900 Prüfungen anderer unveränderter Lanes. Spektrumpublikation 44,1/48/88,2/96 kHz, 262.144 bitidentische Stereo-Wörter und zwölf erkannte Negativkontrollen. Ressourcenprobe mit drei zugestellten Ablehnungen und drei Positivkontrollen, freigegebenes Budget am Ende 0.

Der neue `mda-gui-independent.cpp`-Probe ohne Argumente endete mit Exit 0. Alle 211 geprüften Regler stellten echten gespeicherten Default plus genau ein begonnenes und beendetes Host-Gestenpaar wieder her. Zehn transformierte Treffertests an 552/920/1380 px bestanden, Projekt-Reopen stellte 1380×900 wieder her, Laden eines auf 552 px gespeicherten Presets behielt 1380 px. Direkte GUI-Handler verifizierten eine Umordnung, eine Entfernung mit stabiler Bank-ID und ein Modul-Bypass-Update. Der Übersteuerungsfall mit L=1,25/R=−1,50 ergab 256 exakte PCM-Wörter, `OUT 3.5 dBFS  OVER`, danach erfolgreiche Quittierung und Wegfall von `OVER`. Das spezifiziert weder den Lauf im Windows-VST3 noch Windows-OS-Zeiger/DPI oder DAW-Automationsaufzeichnung. Reproduktion mit `mda-gui-build.py compile|link` gegen den separaten Linux-Build und `DISPLAY` am isolierten Xvfb.

### Reproduzierter Dateidialogbefund

Der neue `mda-gui-independent file`-Modus lief gegen das exakte Shared-Code-Archiv mit realem Editor, JUCE-Fallback-Dateidialog und Xvfb. Die Gegenprobe wählte zuerst die vorhandene `song.mdarack`. JUCE zeigte seine Überschreibwarnung an, und die Probe bestätigte die bestehenden Bytes vor Abbruch. Danach wählte sie die nicht vorhandene Datei `song.txt` im selben temporären Verzeichnis und löste die tatsächliche Save-Schaltfläche aus. Es erschien keine weitere Überschreibwarnung. `song.txt` blieb abwesend. `song.mdarack` war bytegenau der neue Output von `Processor::saveProjectState` und die vorherigen Bytes waren ersetzt. Exit 1 kennzeichnet diesen reproduzierten Produktfehler. Der erstmalige Xvfb `BadAtom` wurde über dieselbe WM-Atom-Initialisierung wie die bestehende X11-Host-Fixture beseitigt. Ein zweiter Probeversuch scheiterte am erwarteten Seedtext, weil JUCEs `replaceWithText` die Zeilenenden transformiert. Die endgültige Probe schreibt und überprüft die Seedbytes explizit und führt danach beide Dialogfälle bis zum Ende aus. Logs liegen in `mda-gui-file-final.log`. Native Windows-Dialogausführung bleibt NOT RUN.

Der Linux-VST3-Modulbau des unveränderten Checkouts scheiterte dagegen beim Kompilieren des generierten Wrappers. Xlib definiert `Status` als Makro, das `project_stream::Status` in den nachgeladenen Produkthadern umschreibt. Der GUI-Shared-Code baut unabhängig davon, und alle obigen Ausführungen verwenden dessen unveränderte Objektdateien. Ein lokal bereinigter Wrapper kann nur als diagnostische ABI-Fixture gelten.
