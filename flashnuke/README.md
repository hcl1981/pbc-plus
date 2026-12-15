# Flash-Nuke

Löscht den ganzen Flash-Speicher des PicoBoy Color Plus (16 MB): Firmware, MicroPython-Dateisystem,
ROMs, Spielstände, alles. Danach ist das Gerät leer wie ab Werk und meldet sich beim nächsten
Einstecken von selbst im BOOTSEL-Modus.

Wozu: Drag & Drop einer UF2 überschreibt nur den Bereich, den die neue Firmware braucht. Was weiter
oben im Flash liegt (ein altes Dateisystem, ROMs, Spielstände eines Emulators), bleibt stehen. Wer
ein Gerät wirklich sauber weitergeben will, spielt vorher `flashnuke.uf2` auf.

Aufspielen wie jede UF2 (BOOTSEL halten, einstecken, Datei auf das Laufwerk ziehen). Das Programm
läuft aus dem RAM, zeigt einen Fortschrittsbalken und braucht etwa eine Minute. Währenddessen nicht
abziehen; passiert es doch, ist nichts kaputt, der Speicher ist dann nur halb geleert.

Bauen: `./build.sh`, Ergebnis `../dist/flashnuke.uf2`. Der Ordner `pbc/` ist die Bibliothek aus dem
C-Buch (Lizenzen in `pbc/LIZENZEN.txt`), `main.c` steht unter MIT.

Geprüft im Emulator PBConPC (ein bespieltes Abbild ist danach vollständig leer), am echten Gerät
noch nicht.
