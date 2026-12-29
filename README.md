# VESPRO — L'Ora Pendente

Un souls-like originale in 3D, con motore grafico, audio, fisica e meccaniche scritti da zero in
C++17 (Win32 + Direct3D 11, nessuna libreria di terze parti). Ambienti, armature, suoni e musiche sono
generati dal codice. In `assets\` ci sono i materiali che il codice non inventa: la pianta del centro
di Pisa (© OpenStreetMap contributors, [licenza ODbL](https://www.openstreetmap.org/copyright)),
texture e cieli di [Poly Haven](https://polyhaven.com), corpi, vestiti e capelli di MakeHuman (CC0) e
la camminata e la corsa registrate dal laboratorio di motion capture della Carnegie Mellon (uso libero,
ma i file di movimento non vanno rivenduti in sé).
Elenco completo in `assets\CREDITI.txt`.

**Pisa, 16 giugno 2031, sera della Luminara.** Sotto la città si accende per la prima volta il
Pendolo Isocrono, una macchina per tornare indietro di sessanta secondi. Qualcosa va storto: quando
riapri gli occhi tutti gli orologi segnano le 21:17, e per strada ci sono solo gli Scordati.

> La trama completa, con scelte e finali, è in `docs\STORIA.md`: **contiene tutti i colpi di scena**.
> Se vuoi giocarla senza saperli, non aprire quel file (né `src\game\story.cpp`).

## Giocare

Doppio clic su `build\Vespro.exe` (dopo un clone l'eseguibile non c'è ancora: vedi
[Compilare](#compilare)). Requisiti: Windows 10/11 a 64 bit, scheda con Direct3D 11.
La cartella `assets` deve restare accanto a `build` (senza, il gioco parte ma con superfici in tinta
unita).

Il gioco parte a schermo intero (**Alt + Invio** per la finestra). Al primo avvio compila gli shader
e li conserva: le volte successive il caricamento è più rapido.

| Azione | Tastiera e mouse | Controller |
|---|---|---|
| Muoversi / camera | WASD / mouse | stick sinistro / destro |
| Correre | Shift | tieni premuto B |
| Accovacciarsi | Ctrl | L3 |
| Schivata (senza direzione: passo indietro) | Spazio | B |
| Salto | C | A |
| Attacco leggero (combo di 3) / pesante | click sinistro / F | RB / RT |
| Rintocco | V | LT |
| Parata; all'ultimo istante devia | click destro | LB |
| Aggancia il bersaglio | Q o click centrale | R3 |
| Fiala di luce (cura) | R | X |
| Parla, leggi, fermati al lumino | E | Y |
| Mappa di Pisa | M | View |
| Avanti nei dialoghi / scegli | Invio, E o click | A |
| Salta introduzione o battute | Esc | B |
| Pausa (Diario, Opzioni, Comandi) | Esc | Start |

### Tecniche

In gioco: **Comandi → Tecniche di combattimento**.

| Tecnica | Come si fa |
|---|---|
| Colpo caricato | tieni premuto F finché la lama brilla, poi rilascia (una schivata annulla) |
| Affondo in corsa | click sinistro mentre corri |
| Fendente di rimessa | click sinistro alla fine di una schivata |
| Colpo in salto / schianto | in aria: click sinistro / F (lo schianto colpisce tutt'attorno) |
| Contrattacco di guardia | F subito dopo aver parato |
| Pugnalata alle spalle | click sinistro dietro un nemico (non un guardiano) |
| Schivata perfetta | schiva all'ultimo: il tempo rallenta e il colpo seguente fa più danno |
| Rintocco | V, costa 50 di Slancio (barra dorata: si riempie colpendo e schivando) |
| Furtività | accovacciato i nemici ti notano molto più tardi |

**Fisica:** il movimento ha inerzia, il salto conserva lo slancio, si può salire su barili e
ostacoli bassi, barili e giare si sfondano con la spada o rotolandoci contro. Mantelli, stendardi,
cadute dei corpi e schegge sono simulati.

## La partita

**La città:** il centro storico vero, ricostruito dalla pianta di OpenStreetMap: Lungarni, Ponte di
Mezzo, Borgo Stretto, Piazza dei Cavalieri, Via Santa Maria, Piazza dei Miracoli, Santa Maria della
Spina, San Paolo a Ripa, la Cittadella, il Giardino Scotto. Si va dove si vuole: **M** apre la carta
con l'obiettivo, le persone da aiutare e i lumini.

**Il percorso:** cinque guardiani; la parte centrale si affronta nell'ordine che si preferisce. Ci sono
persone da incontrare e aiutare, e episodi del **2019** da rigiocare (si possono saltare dalla pausa).
I **lumini** curano, fanno tornare i nemici, permettono di potenziarsi con gli **echi** e di spostarsi
da uno all'altro cliccandoli sulla carta. Morendo, gli echi restano dove si cade: si ha una sola
occasione di recuperarli.

**Durata:** indicativamente dai 40 minuti a un'ora. È una stima (cammino e dialoghi contati dal bot,
combattimenti ipotizzati): non è ancora stata cronometrata da una persona.

**Difficoltà:** dal menu iniziale o da **Opzioni**, anche a partita in corso: Facile, **Normale**,
Difficile, Incubo. Cambiano quanto fanno male i nemici, quanto ne fai tu e quanto aspettano fra un
attacco e l'altro.

**Scelte:** durante la partita alcune persone chiedono qualcosa. Le risposte cambiano cosa si
ottiene, chi si incontra dopo, l'aiuto ricevuto nei combattimenti, il cielo e il finale (quattro in
tutto). Esc non sceglie mai al posto tuo.

**Frammenti:** dieci documenti sparsi per la città raccontano quello che nessuno dice. Si rileggono
nel **Diario** (menu di pausa). Uno di loro serve per arrivare al finale migliore.

Salvataggi, opzioni e log: `%LOCALAPPDATA%\Vespro\` (la città salva in `save_citta.txt`; i salvataggi delle versioni precedenti restano intatti).

## Grafica

Lo stile predefinito è **a cartone**, dipinto: tre toni netti dal bordo a pennellata, ombre blu e luci
calde, contorni a inchiostro più grossi sulle sagome, texture disegnate, occhi con il riflesso e un cielo
con nuvole, luna e stelle. In **Opzioni → Stile grafico** si torna a **Realistico**.

In **Opzioni** si sceglie la qualità (Bassa / Media / Alta / Ultra), la risoluzione 3D (50–150 %),
V-Sync e schermo intero. In **Opzioni → Effetti grafici** ogni effetto si accende e spegne da solo:
ombre (tre cascate), texture fotografiche, rilievo dei pavimenti, occlusione ambientale, riflessi,
luce volumetrica, nebbia, erba, anti-aliasing (temporale / FXAA / no), bloom, vignettatura, luci
dinamiche, **Personaggi** (Scolpiti / Classici), usura delle superfici, interni dietro le finestre e
foglie degli alberi (Ritagliate / Semplici).

In stile realistico il motore usa illuminazione PBR con luce ambientale ricavata dai cieli HDR, ombre con penombra che si
allarga allontanandosi da chi le fa, e riflessi in spazio schermo (riflettono solo ciò che è visibile
nell'inquadratura).

**Personaggi:** corpi con scheletro, volti, capelli e vestiti; armature a piastre, tonache di panno e
statue costruite dal codice sulla stessa corporatura. Camminando e correndo usano movimenti
registrati da persone vere. Il movimento registrato riguarda solo il disegno: colpi e collisioni sono
identici con i personaggi classici.

**Città:** facciate con cornici, persiane, balconi, botteghe, finestre con la stanza dietro e tetti a
coppi; Duomo, Battistero, Camposanto, Torre, Spina e le altre chiese. Nelle strade ci sono fioriere,
edera, manifesti, insegne, panni stesi, festoni, lumini appesi, biciclette, panchine e tavolini. I
dettagli minuti si disegnano entro circa 85 m.

**Effetti:** stelle, scintille e gocce sui colpi, scie delle lame, parate e schivate che si vedono,
fiamme disegnate su bracieri, lanterne e lumini, correnti, schiuma e lumi riflessi sull'Arno, lucciole
sui prati e lungo le rive.

**Illustrazioni (facoltative):** se in `assets\arte\` ci sono ritratti e tavole, il gioco li usa nei
dialoghi e nelle scene iniziali. I testi per generarli sono in
[`docs\PROMPT_IMMAGINI.md`](docs/PROMPT_IMMAGINI.md).

**Prestazioni:** su una RTX 3070 a 2560×1440 un fotogramma richiede da 6,2 a 9,2 ms in stile cartone e
fino a 10,3 ms in realistico (misurato con `--tempi`; per 60 fotogrammi al secondo ne bastano 16,7). La
geometria della città occupa circa 1,6 GB di memoria video.

Se il gioco va a scatti, in ordine: **Risoluzione 3D** più bassa, **Ombre** Medie, **Erba** Rada,
**Riflessi** spenti, **Personaggi** Classici.

## Compilare

Serve dopo un clone e dopo ogni modifica al codice. Il repository non contiene né l'eseguibile né il
compilatore: scarica l'archivio `ucrt-x86_64` di
[llvm-mingw](https://github.com/mstorsjo/llvm-mingw/releases) ed estrailo in `tools\`.

Poi doppio clic su `build.bat`: compila, e premendo un tasto avvia il gioco (`build.bat nopause`
compila soltanto).

La cartella `assets` è nel repository. Se si rovina o manca, si riscarica (circa 500 MB, ogni file
verificato con la sua impronta) con

```powershell
powershell -ExecutionPolicy Bypass -File tools\fetch-assets.ps1
```

Con `-SoloPersonaggi` scarica solo corpi e movimenti.

## Verifiche automatiche

```powershell
.\build\Vespro.exe --test     C:\percorso\cartella   # un bot gioca la partita; scrive test_report.txt
.\build\Vespro.exe --shots    C:\percorso\cartella   # schermate di menu e interfaccia (vedi Limiti noti)
.\build\Vespro.exe --scene    C:\percorso\cartella   # le inquadrature di titolo, introduzione, dialoghi e finali (spoiler)
.\build\Vespro.exe --chiusura C:\percorso\cartella   # dove si può arrivare a piedi: fiume, case, fessure
.\build\Vespro.exe --tecniche C:\percorso\cartella   # solo le schermate delle tecniche (più leggero)
.\build\Vespro.exe --motion   C:\percorso\cartella   # fotogrammi presi durante il movimento
.\build\Vespro.exe --personaggi C:\percorso\cartella # personaggi, passi, monumenti (classico e scolpito)
.\build\Vespro.exe --ricordi  C:\percorso\cartella   # gli episodi del 2019 giocati e fotografati (spoiler)
.\build\Vespro.exe --citta    C:\percorso\cartella 45 # foto lungo le strade, ogni 45 m, nelle due direzioni
.\build\Vespro.exe --tempi    C:\percorso\cartella   # tempi per fotogramma: città, folla, mischia, fuochi
.\build\Vespro.exe --effetti  C:\percorso\cartella   # colpi, fuoco, Arno e lucciole fotografati dal vivo
```

Sono programmi senza console: in PowerShell usare `Start-Process ... -Wait`.
Il test controlla comandi (messaggi di tastiera e mouse), tecniche, fisica, difesa, morte contro un
boss, la partita intera fino al finale, tutte le combinazioni di scelte e il salvataggio. Il bot però
abbatte i boss da invulnerabile: verifica che tutto funzioni, **non** che sia bilanciato.

## Struttura

```
src/
  core/       matematica, rumore, log
  platform/   finestra, input (tastiera, mouse, XInput), audio sintetizzato
  render/     renderer D3D11, shader HLSL, caricamento texture e cieli, mesh procedurali, testo
  game/       dati e bilanciamento (data.cpp), storia e dialoghi (story*.cpp), animazioni, mondo,
              combattimento, IA, menu, HUD, mantelli e cadute simulate (cosmetics.cpp);
              la città dalla mappa (map, city, town, modules, monuments) e la carta (mapview)
  tests.cpp   bot di verifica e cattura schermate
  unity.cpp   elenco dei sorgenti compilati (aggiungere qui i nuovi .cpp)
```

Per ritoccare la difficoltà basta modificare `src/game/data.cpp` (salute, danni, tempi degli attacchi).

## Limiti noti e prossimi passi

- Sono registrate **solo camminata e corsa**. Attacchi, schivate, parate, cadute e gesti sono ancora
  calcolati dal codice.
- I volti non si muovono (niente espressioni né labiale).
- Le tonache seguono le gambe ma non sono stoffa simulata; solo i mantelli lo sono.
- La città è modellata dal codice: da vicino restano forme squadrate, e alcuni edifici minori hanno
  muri ciechi.
- Il combattimento, l'audio, il controller e il ritmo della storia non sono ancora stati provati a
  lungo da una persona.
- In `--shots` alcune inquadrature dei luoghi usano ancora le coordinate del vecchio percorso a
  corridoio e non mostrano più quello che dicono: per la città usare `--citta`, `--monumenti` e
  `--ricordi`.
- Le difficoltà diverse da Normale sono verificate nei numeri dal test, ma non ancora provate giocando.

## Contribuire

Idee, segnalazioni e correzioni sono benvenute.

- Per un problema o una proposta apri una **Issue**: cosa hai fatto, cosa è successo e che scheda
  video hai.
- Per cambiare il codice fai un **fork**, modifica, compila con `build.bat`, esegui `--test` (vedi
  [Verifiche automatiche](#verifiche-automatiche)) e apri una **pull request**.

**Spoiler:** `docs\STORIA.md` e `src\game\story*.cpp` raccontano tutta la trama.

Le modifiche che proponi vengono distribuite con la stessa licenza del progetto.

## Licenza

Copyright © 2026 chricracra.

Il codice e i documenti del progetto sono software libero, distribuiti con la
[GNU General Public License versione 3](LICENSE): puoi usarli, studiarli, modificarli e
ridistribuirli; chi distribuisce una versione modificata deve rilasciarne il codice con la stessa
licenza. Sono forniti senza alcuna garanzia.

I materiali in `assets\` non sono coperti da questa licenza: sono di altri autori e hanno le loro
condizioni, elencate in `assets\CREDITI.txt`.
