# Stato del lavoro — punto di ripresa (28 dicembre 2026)

Fase C: storia di circa 40 minuti, città continua ed esplorabile, grafica più ruvida e meno poligonale.
Trama in `STORIA.md` (spoiler), piano in `PIANO.md`.

## Attenzione

**La versione attuale non è giocabile fino in fondo: il prologo si blocca.** Vale sia per «Nuova partita»
sia per un salvataggio precedente (che non ha ancora visto il prologo). L'ultima versione completa è
quella su GitHub. **Non pubblicare su GitHub prima di aver sistemato i punti 1 e 2.**

## Fatto

- Città: monumenti rifatti, vetrine, insegne, auto, niente colonne mancanti né archi sospesi,
  Santo Stefano chiusa (commit `4227e8b`, `da8226a`; prova completa superata allora).
- Nina bambina, Elia ragazzo, Bruno, Ada, Tommaso: modelli (commit `c88b6e1`).
- Scritto e compilabile, ma **non ancora verificato**:
  - ricordi giocabili del 2019 (`src/game/memory.cpp`): prologo, guglie della Spina, mercato, caduta;
    si dà la mano a Nina tenendo F o il tasto destro;
  - testi di tutta la storia nuova, epiloghi di Ada, Bruno e Marta (`story.cpp`);
  - tre pesi in ordine libero, Ada e Tommaso, Bruno e i quattro lumini di Rosa, scelta di Marta,
    radio di Marta (`story_game.cpp`, `game.cpp`);
  - salvataggio versione 4, interfaccia dei ricordi, gente e banchetti del 2019, fuochi e lumini
    sull'Arno (`scene.cpp`, `hud.cpp`);
  - il bot delle prove sa giocare ricordi e incarichi (`tests.cpp`).

## Prossimi passi, in ordine

1. **Coordinate dei ricordi** (`memory.cpp`, funzione `memoryDef`): molte finiscono nell'Arno o dentro
   un muro. Sono state ricavate da una mappa a caratteri della zona:
   - lungarno (prologo e caduta): la sponda è in diagonale, z ≈ -15 a x = -70, -19 a x = -56,
     -24 a x = -33, -29 a x = -17; si cammina a sud di quella linea. Prologo: partenza (-116,-20),
     banco di Rosa (-83,-19), folla (-62,-21), spalletta (-47,-23), fine (-30,-27.5). Caduta:
     partenza (-68,-19), mano (-50,-23), fuochi (-40,-25). Spostare anche gente e banchetto;
   - Spina: la chiesa occupa circa x -417..-390, z -92..-79, il fiume è a nord-ovest. Partenza
     (-425,-87), tappe (-407,-77), (-386,-82), (-392,-94); gente (-415,-80), (-390,-77), (-420,-90);
   - Vettovaglie: si cammina solo per x > -6 e z > 96. Partenza (0,99), tappe (4,101), (8,104),
     (2,112); spostare lì gente e banchetti.
2. Il crash visto in `--test` (0xC0000005) veniva quasi certamente dalle prove stesse: con il prologo
   bloccato leggevano le scelte di un dialogo mai aperto. La riga è corretta; controllare che il crash
   non si ripresenti.
3. Prova completa verde, con due ordini diversi dei pesi; leggere la riga «STIMA durata».
4. Schermate dei quattro ricordi (controllare la posa delle mani strette, i fuochi, la sera del 2019)
   e di Ada, Bruno, Tommaso; rifare `--personaggi` (vestito di Nina, capelli di Bruno).
5. Voce «Salta il ricordo» in pausa, per chi rigioca.
6. Le apparizioni di Nina sono ancora un pupazzo di luci: usare il modello `K_NINA` luminoso.
7. Schermata mappa (tasto M) e menu di viaggio adatto a 12 lumini.
8. Materiali e forme più ruvidi e meno poligonali (tetti troppo rossi, alberi da cartone, finestre
   piatte); ogni effetto nuovo con la sua voce in Opzioni.
9. README, crediti (OpenStreetMap, MakeHuman), spunte in `PIANO.md`, tempi di disegno (solo con altri
   giochi chiusi).

## Come si prova

```
cmd /c "D:\Soulslike\build.bat nopause"
build\Vespro.exe --test <cartella>        (report: test_report.txt, uscita 0 = tutto superato)
build\Vespro.exe --personaggi <cartella>
build\Vespro.exe --monumenti <cartella>   (con viste.txt: righe "nome ex ey ez tx ty tz")
```
