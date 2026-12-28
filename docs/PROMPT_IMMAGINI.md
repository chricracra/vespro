# Immagini da generare con Gemini

Il gioco funziona anche senza. Quando ci sono, le usa da solo: i **ritratti** compaiono accanto al
riquadro di chi parla e le **tavole** coprono le scene iniziali. Si possono aggiungere anche poche
per volta: basta riavviare il gioco.

## Come fare

1. Apri **una sola chat** con Gemini e usala per tutto: così lo stile resta uguale.
2. Incolla per primo il blocco **Stile**.
3. Poi manda i prompt uno per volta, nell'ordine.
4. Salva ogni immagine col **nome esatto** indicato, in `D:\Soulslike\assets\arte\ritratti\` oppure
   `D:\Soulslike\assets\arte\intro\` (crea le cartelle). Va bene `.png` o `.jpg`.
5. Se un personaggio viene male, chiedi di rifarlo nella stessa chat prima di passare al successivo.
6. Se lo sfondo di un ritratto non viene magenta, il gioco lo mostra come un rettangolo: chiedi di
   rifarlo. La piccola filigrana nell'angolo viene tolta da sola, purché non tocchi la figura.

Comincia dai **ritratti** (servono di più). Le scene iniziali vengono dopo.

## Stile (da incollare per primo)

```
Ti chiederò una serie di illustrazioni per lo stesso videogioco, ambientato a Pisa. Tienile
coerenti fra loro. Stile: cartone animato disegnato a mano, per ragazzi e adulti; contorni
neri netti e spessi; colori pieni con ombre a due toni nette, senza sfumature fotografiche;
palette calda (ocra, terracotta, blu notte); luce di lanterne. Personaggi con proporzioni
realistiche ma viso espressivo e occhi grandi quanto basta. Nessuna scritta, nessuna cornice,
nessuna filigrana disegnata. Non imitare personaggi o opere esistenti: è tutto originale.
Rispondi solo "ok" e aspetta il primo soggetto.
```

## Ritratti

Formato di tutti: **verticale 3:4**, mezzo busto (dalla vita in su), di tre quarti, testa intera
con un po' di margine sopra, **sfondo magenta puro #FF00FF uniforme** (serve per ritagliarli).

Aggiungi in coda a ogni prompt:

```
Ritratto verticale 3:4, mezzo busto di tre quarti, testa intera con margine sopra, sfondo
magenta puro #FF00FF piatto e uniforme, senza ombre sullo sfondo.
```

| File (in `ritratti\`) | Prompt |
| --- | --- |
| `elia.png` | Elia, uomo di 27 anni, capelli castano scuro corti e spettinati, occhi marroni, viso stanco e gentile. Indossa un'armatura medievale color argento con bordi dorati, ammaccata, senza elmo, con la croce pisana bianca sul petto e un mantello azzurro petrolio logoro. Espressione malinconica ma decisa. |
| `nina.png` | Nina, bambina di 8 anni, capelli castani lunghi, occhi marroni, vestito estivo giallo senape con colletto chiaro, scarpe rosse. Sorriso curioso, tiene un lumino acceso in un bicchiere di vetro. |
| `marta.png` | La professoressa Marta Ghelardi, donna sui 60 anni, capelli grigio scuro raccolti in una coda, occhi verdi, camice da laboratorio bianco sopra abiti scuri, una radio portatile in mano. Intelligente e preoccupata. |
| `galileo.png` | Galileo Galilei da giovane, 26 anni, capelli castano ramati folti, barba rossiccia curata, toga blu notte da professore del Cinquecento con una gorgiera bianca a pieghe. Sorriso brillante e un po' vanitoso. |
| `kinzica.png` | Kinzica, giovane donna guerriera medievale, lunghi capelli castano ramati con una treccia sul petto e un cerchietto d'oro con una pietra rossa, occhi grigi, veste rosso mattone e mantelletta color crema bordata d'oro, una spada al fianco. Fiera e leale. |
| `ugolino.png` | Il Conte Ugolino, vecchio nobile medievale magrissimo e scavato, capelli e barba bianchi, occhi grigi infossati, veste rosso cupo, mantelletta di pelliccia scura sulle spalle e una catena d'oro con medaglione. Tormentato e solenne. |
| `ada.png` | Ada, fornaia sui 40 anni, capelli castano ramati raccolti in una coda, un fazzoletto blu in testa annodato sulla nuca, camicetta rossa a righe sottili, gonna marrone e grembiule bianco infarinato con le spalline. Viso buono, occhi lucidi di chi cerca qualcuno. |
| `tommaso.png` | Tommaso, bambino di 10 anni, capelli castani corti, maglia verde a righe e jeans, aria sveglia e un po' spaventata. |
| `bruno.png` | Bruno, vecchio lumaio pisano sui 75 anni, capelli e barba bianchi corti, coppola marrone, giacca da lavoro verde scuro aperta sopra una salopette azzurra e una maglietta bianca, tiene una lunga canna per accendere i lumini. Burbero e dolce. |
| `rosa.png` | Rosa, donna sui 70 anni, capelli bianchi lisci fino alle spalle, occhi verdi, camicetta viola a righe, gonna grigio azzurra e uno scialle color ocra annodato sul petto. Sorriso sereno, luce morbida. |

## Scene iniziali

Formato di tutte: **orizzontale 16:9**. Lascia libero e scuro il quinto in basso: lì va il testo.
Qui lo sfondo è disegnato (niente magenta).

Aggiungi in coda a ogni prompt:

```
Illustrazione orizzontale 16:9 nello stesso stile, inquadratura cinematografica in cui si capisce
subito chi è il protagonista, fascia in basso scura e senza dettagli.
```

| File (in `intro\`) | Prompt |
| --- | --- |
| `01_luminara.png` | Pisa la sera della Luminara: l'Arno visto da un ponte, i palazzi dei lungarni disegnati da migliaia di lumini, riflessi sull'acqua, folla in ombra. |
| `02_pendolo.png` | Un laboratorio segreto sotto la città: un enorme pendolo di ottone e cristallo dentro un anello di macchinari, e tre persone piccole davanti (usa Marta ed Elia dei ritratti, Elia in giacca blu). |
| `03_prova.png` | Marta, col camice, in primo piano davanti al pendolo acceso, con la mano su una leva; dietro di lei Elia alla consolle. |
| `04_conferma.png` | Primo piano di Elia in giacca blu, illuminato dallo schermo, la mano che trema sopra un tasto; sullo schermo solo luci, senza numeri leggibili. |
| `05_2117.png` | Il pendolo che esplode in una luce bianca e viola, la torre di Pisa sullo sfondo, orologi che si fermano, lumini spazzati via. |
| `06_risveglio.png` | Elia si risveglia a terra di notte sul lungarno, con addosso un'armatura medievale che non aveva, fra rottami di macchinari; la città è buia e deformata. |
