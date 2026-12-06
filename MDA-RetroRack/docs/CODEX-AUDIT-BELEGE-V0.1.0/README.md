# Belege zu 125A MDA RetroRack V0.1.0

Produktpin 776b2d07c5e2535d89b4dc5ad6a4e414674c4aff. Die Ausführung verwendet Linux x86-64. Der [Hauptbericht](../CODEX-FULL-AUDIT-V0.1.0.md) dokumentiert Prüfumfang, Resultate und Freigabeurteil.

- inventory enthält den Git-Baum und automatisch erfasste Funktionen.
- logs enthält CTest/JUnit, öffentliche Host- und GUI-Modi, Validator, GitHub-Windows-Schrittstatus und separate Gegenproben.
- detail enthält Originalvergleich, die Effekt-Zuordnung und das vollständige GUI-Reglerinventar.
- probes enthält Prüfquellen. GCC C++20, Release und strenge FP-Optionen (-fno-fast-math -ffp-contract=off) verwenden. Absolute Include- und Buildpfade bei Bedarf an den aktuellen Checkout anpassen.

Öffentliche Linux-Proben kompilieren mit dem VST3-Headerpfad unter JUCE/modules/juce_audio_processors_headless/format_types/VST3_SDK und -ldl. Die separaten SDK-Stream-Proben verwenden zusätzlich die gepinnte vstpresetfile.cpp nebst SDK-Unterstützungsbibliotheken. public_state.cpp bindet den Originaltesthost aus MDA-RetroRack/tests ein und benötigt -lX11 sowie einen neuen, noch nicht existierenden Pfad zum temporären Prüfdokument. Process-Context und Bypass dynamisch gegen die Moduldatei aus dem diagnostischen Bundle prüfen. Für GUI-Proben die Unix-Makefiles-Flags und die Shared-Code-Bibliothek des registrierten CMake-Auditziels verwenden. DISPLAY zeigt auf eine isolierte Xvfb-Sitzung.

Die Linux-ABI-Fixture ist aus dem gepinnten Produktstand gebaut. Einzige lokale Source-Output-Abweichung ist #undef Status unmittelbar vor den Projekt-Includes in der von CMake erzeugten Build-Datei MdaVst3Wrapper.cpp. Der Standard-Buildabbruch ist im Log erhalten. Die Git-Produktquellen blieben unverändert.

Exit 1 in den separaten Transport-, Bypass-, Datei- und Stream-Proben bezeichnet einen reproduzierten Produktfehler. Der DSP-Gegenprobenlauf mda-dsp-public meldet dagegen Exit 0 bei erfolgreicher Reproduktion seiner erwarteten Abweichungen. Die Diagnosen und Kontrollen stehen in den Einzelprotokollen.

Unter `logs/first-runs/` stehen die vorbereitenden Läufe, Wiederholungen und Harness-Fehler. Die für Befunde ausgewerteten finalen Läufe sind im Hauptbericht und in den Detailberichten belegt.
