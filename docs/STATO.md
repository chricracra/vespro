# Stato del lavoro — punto di ripresa (28 dicembre 2026)

Fase C (storia di circa 40 minuti, città continua ed esplorabile, grafica più ruvida e meno
poligonale): **tappe di `PIANO.md` completate**. Trama in `STORIA.md` (spoiler).

Commit solo locali: **pubblicare su GitHub solo quando viene chiesto**.

## Cosa resta

- Prova a mano da parte di una persona: sensazione del combattimento, audio a orecchio, controller,
  camera col mouse, ritmo del prologo, ricordi e dialoghi. La durata (40–60 minuti) è una stima.
- Possibili migliorie, se richieste: animazioni registrate per attacchi e schivate, espressioni dei
  volti, più foto di controllo nelle vie secondarie (finora una ogni 45 m).
- La geometria della città occupa circa 1 GB di memoria video.
- `--shots`: le inquadrature dei luoghi e dei boss sono ancora quelle del percorso a corridoio.
- Tempi: `--tempi` ripetuto dopo le ultime modifiche ai portici e alle ombre è valido ovunque tranne
  Piazza dei Miracoli (misura sporcata da un altro gioco avviato nel frattempo): da rifare.

## Da sapere sulla città

- I portici di Borgo Stretto si decidono guardando se la via con quel nome passa davanti al muro,
  non dalla via più vicina: la più vicina è spesso il sentiero senza nome disegnato sotto il portico.
- Un sentiero che corre sotto un portico non deve generare un voltone (`porticoWalk` in `town.cpp`),
  o il soffitto del voltone taglia gli archi.

## Come si prova

```
cmd /c "D:\Soulslike\build.bat nopause"
build\Vespro.exe --test <cartella>        (report: test_report.txt, uscita 0 = tutto superato)
build\Vespro.exe --ricordi <cartella>     (i quattro ricordi giocati e fotografati)
build\Vespro.exe --citta <cartella> 45    (le posizioni delle foto sono in citta.log)
build\Vespro.exe --personaggi <cartella>
build\Vespro.exe --tempi <cartella>       (solo con altri giochi chiusi)
build\Vespro.exe --monumenti <cartella>   (con viste.txt: righe "nome ex ey ez tx ty tz")
```
