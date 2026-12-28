# Piano di lavoro — VESPRO, L'Ora Pendente

Trama e traccia: `docs/STORIA.md`. Salvataggi: `%LOCALAPPDATA%\Vespro\`.

## Fase D — difetti dalla prova a mano (richiesta del 28/12/2026)

- [x] 1. Vie chiuse, muri attaccati da entrambi i capi
- [x] 2. Parapetti dei ponti continui, niente Arno a piedi
- [x] 3. Quattro livelli di difficoltà
- [x] 4. Grafica più marcata: stile a cartone, vita di strada, illustrazioni facoltative (le immagini
      sono da generare: `PROMPT_IMMAGINI.md`)
- [x] 5. Inquadrature delle scene

## Fase C — Pisa vera, storia lunga, grafica più ruvida (richiesta del 28/12/2026)

Richiesta: storia più lunga (circa 40 minuti, ora sono 13 secondo `time=773` del salvataggio) e
coinvolgente; niente case troncate o colonne mancanti; la vera Pisa esplorabile, non solo il corridoio
verso i boss; texture più ruvide e reali, meno poligoni visibili; modelli scaricati se ci sono,
altrimenti creati.

Vincoli: commit locali a ogni tappa, **push solo quando l'utente lo chiede** (repository pubblica).
60 fps a 2560×1440 su RTX 3070 (base misurata: media 10,1 ms, peggiore 19,1). Niente marchi veri sulle
insegne, niente murale "Tuttomondo" (protetto). OpenStreetMap: ODbL, citare «© OpenStreetMap
contributors» in CREDITI, README e nel gioco.

### Decisioni
- **Mappa**: `tools/fetch-map.ps1` estrae da Overpass (edifici anche multipolygon, strade, acqua,
  piazze, verde, mura, alberi) e scrive `assets/map/pisa.txt` in metri, x = est, z = nord, origine sul
  Ponte di Mezzo. Area giocabile: centro storico (Corso Italia – Lungarni – Miracoli, Cittadella,
  Spina, Scotto); fuori solo volumi semplici.
- **Geometria**: celle di 48 m in x e z, due livelli (vicino: aperture vere, moduli ripetuti; lontano:
  volumi con finestre piatte). La distanza non toglie mai muri, tetti o colonne. Moduli (finestre,
  persiane, porte, colonne) istanziati e raccolti ogni fotogramma.
- **Collisioni**: poligoni degli edifici in griglia (spinta fuori dai lati, punto-nel-poligono).
- **Navigazione**: grafo delle strade OSM per bot di test, nemici che aggirano gli angoli, Nina.
- **Mappa a schermo** (tasto M) con luoghi scoperti e obiettivo.
- **Attori**: `hitMask` a 64 bit non basta più (indici > 63): passare a bitset.
- **Salvataggio**: nuova versione; i vecchi non si caricano nella città nuova e non si cancellano.

### Tappe
- [x] 1. Mappa scaricata, caricata e disegnata (volumi), camminabile, con collisioni
- [x] 2. Fetta finita: Lungarni, Ponte di Mezzo, una via laterale, al livello finale; misurare a
      1440p, guardare le foto lungo le strade, consultare l'advisor
- [x] 3. Resto della città e monumenti; foto lungo il grafo (ogni 45 m, non ogni 15–20: 266 foto)
- [x] 4. Gioco sulla mappa: lumini, nemici, arene (ponte rettangolare), ponti chiusi prima del Campione
- [x] 5. Storia: prologo e ricordi con Nina, radio di Marta, Ada, Bruno, due boss nuovi, finali
- [x] 6. Materiali: intonaco scrostato su mattone, colature, sporco alla base, lastricato nuovo,
      usura di terreno e tetti, finestre con interni, spalle dei civili, foglie ritagliate. Oggetti CC0
      scaricati: nessuno (solo texture)
- [x] 7. Test aggiornati (bot sul grafo), README, CREDITI, stima della durata (dichiarata come stima)

## Fasi precedenti (consegnate il 28/12/2026)

Fase A: storia a Pisa a corridoio. Fase B: corpi MakeHuman CC0 con armature, camminata e corsa CMU,
facciate e monumenti rifatti, ombre morbide. Copie locali in `backup\v1`…`v6`. Restavano da fare:
provare a mano, animazioni registrate per attacchi e schivate, volti.
