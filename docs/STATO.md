# Stato del lavoro — punto di ripresa (28 dicembre 2026)

Fase C: storia di circa 40 minuti, città continua ed esplorabile, grafica più ruvida e meno poligonale.
Trama in `STORIA.md` (spoiler), piano in `PIANO.md`.

## Dove siamo

La partita si completa dall'inizio al finale (verificato dal bot, 0 controlli falliti). Commit solo locali:
**pubblicare su GitHub solo quando viene chiesto**.

Fatto: città corretta (colonne, archi, insegne, monumenti); ricordi giocabili del 2019 con la mano di
Nina; la caduta messa in scena; tre pesi in ordine libero; Ada, Tommaso, Bruno, Marta; salvataggi
precedenti compatibili; «Salta il ricordo» in pausa; apparizioni di Nina col modello vero.

## Prossimi passi, in ordine

1. Schermata mappa (tasto M) con viaggio fra i lumini.
2. Ritocchi ai ricordi: inquadrare chi parla; luce diurna per Spina e mercato; finale del prologo;
   fuoco viola sulla battuta; la caduta senza gambe che spuntano; mani a contatto.
3. Grafica, un commit per passo (viste fisse prima e dopo): case tagliate; pavimentazione; case della
   riva opposta; intonaci, tetti, finestre; lampioni e spalle dei civili; alberi. Ogni effetto nuovo con
   la sua voce in Opzioni.
4. Crediti OpenStreetMap e MakeHuman (README, CREDITI, gioco), spunte in `PIANO.md`, `--tempi` rifatto
   (anche dentro un ricordo; solo con altri giochi chiusi).

## Come si prova

```
cmd /c "D:\Soulslike\build.bat nopause"
build\Vespro.exe --test <cartella>        (report: test_report.txt, uscita 0 = tutto superato)
build\Vespro.exe --ricordi <cartella>     (i quattro ricordi giocati e fotografati)
build\Vespro.exe --citta <cartella>
build\Vespro.exe --personaggi <cartella>
build\Vespro.exe --monumenti <cartella>   (con viste.txt: righe "nome ex ey ez tx ty tz")
```
