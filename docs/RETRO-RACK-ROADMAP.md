# 125A RetroRack – Ideen und Roadmap

Stand: 2026-12-03. Sammlung der mit dem Eigentümer diskutierten Kandidaten. Keine Entwicklungs- oder Veröffentlichungsfreigabe für weitere Projekte. Gemeinsames Repository, eigenständige Produktordner, Plugin-Identitäten, Versionen, Builds, QA und Pakete. Keine fremden proprietären Ressourcen in öffentlichem GitHub oder CI.

## Aktuelle Reihenfolge

1. **125A EMU RetroRack** – vorhandenes Plugin, 23 originale E-MU Emulator X3 Effekte. Umbenennung der akzeptierten privaten V1.0 bei unveränderter VST3-Identität, DSP und Projektkompatibilität. Neuer Build und private Paketierung getrennt qualifizieren.
2. **125A MDA RetroRack** – nächstes geplantes Produkt. Originale mda-DSP-Algorithmen aus verfügbarem Quellcode, JUCE, Rack-Bedienung und Carbon-Design. Upstream: https://github.com/steinbergmedia/vst3_public_sdk/tree/master/samples/vst/mda-vst3 . Effektinventar, exakte Quellrevision und Lizenz je Datei verifizieren; Instrumente nicht Teil des Effekt-Racks. Eigenständige VST3-IDs und native portable Architektur ohne EMU-Engine.
3. **125A Antress RetroRack** – Recherchekandidat, vorgeschlagen vor Kjaerhus. Modern Plugins, insbesondere klassische Kompressoren und EQs: Apophis, Lost Angel, Seventh Sign, Fire Chainer, Black Dragon, Deathcore, Vacuumer, Analoguer. Originalseite: https://antress.blogspot.com/ . Historischer Hinweis auf SynthMaker-DIY-Projektdateien (.osm), „Do It Yourself! (v1.10)“, mutmaßliches Archiv ModulePacks1100.zip. Tatsächlicher Inhalt, Verfügbarkeit, Vollständigkeit und Lizenz ungeprüft. Nicht voraussetzen, dass alle Effekte enthalten oder frei portierbar sind.
4. **125A Kjaerhus RetroRack** – Classic Series: Auto-Filter, Chorus, Compressor, Delay, EQ, Flanger, Master Limiter, Phaser, Reverb. Alte proprietäre VST2-Plugins; kein bestätigter öffentlicher Originalquellcode. Recherchehinweise auf externe Rekonstruktionen: https://github.com/AnClark/ClassicChorus-RE01 , https://github.com/AnClark/ClassicFlanger-RE01 , https://github.com/AnClark/ClassicReverb-RE04 , https://github.com/AnClark/ClassicMasterLimiter-RE01 . Exakte Verfügbarkeit, Lizenz, Umfang und Originalklang erneut prüfen. GPL-Code nicht unbesehen übernehmen.
5. **125A Ultrafunk RetroRack** – Sonitus:fx Suite: Compressor, Delay, Equalizer, Gate, Modulator, Multiband, Phase, Reverb, Surround, Wahwah. Proprietäre Cakewalk/Ultrafunk-Technologie; moderne Cakewalk Core VST3-Nachfolger als Recherchehinweis. Rechte, Algorithmusgleichheit und Zugriff ungeklärt; zurückgestellt.
6. **125A Timeworks RetroRack** – Sonic Timeworks Mastering / Studio Bundle. Interessante Kandidaten: CompressorX, Mastering Compressor, Equalizer, Mastering Equalizer, Mastering Limiter, Delay 6022, Reverb 4080/4080L, Phazer. Historischer Hinweis auf 64-Bit-VST2 Equalizer V1; übrige Formate und genaue Bundle-Zusammensetzung verifizieren. Kein bestätigter öffentlicher Originalquellcode; Rechte ungeklärt. Zurückgestellt.

## Gemeinsame Prinzipien

- Originalklang und Parameterverhalten priorisieren. Keine bloßen Nachahmungen als Original bezeichnen.
- Vor Implementierung Originalquellen, Lizenz, Weiterverbreitungsrechte, verfügbare Binärformate und Referenzmessungen prüfen. Freeware ist nicht automatisch Open Source.
- JUCE für neue Produkte; gemeinsame GUI-Sprache, aber keine voreilige gemeinsame DSP-Engine oder feste EMU-Quantum-Abhängigkeit.
- Für jedes Produkt eigenständige IDs, Presets, Projektzustand, CI-Pfadfilter, Tests, Audit und Installationspakete.
- Erst nach tatsächlichen Referenz-, Host- und Realtime-Prüfungen Freigabe. Plattformen separat qualifizieren.
- Diese Liste enthält Ideen und vorläufige Recherchehinweise aus dem Gespräch, keine abschließend verifizierten Quellen- oder Lizenzgutachten. Nach MDA neue Kandidaten bewusst auswählen; keine automatischen Builds oder Entwicklungsstarts für die vier zurückgestellten Kandidaten.
