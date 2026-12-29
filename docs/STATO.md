# Stato del lavoro — punto di ripresa (29 dicembre 2026)

Dopo la prova a mano dell'utente sono stati affrontati i cinque difetti segnalati. Trama in
`STORIA.md` (spoiler). Commit solo locali: **pubblicare su GitHub solo quando viene chiesto**.

## Fatto in questa tornata

1. **Vie chiuse**: muri di chiusura fra le case, attaccati a entrambi i capi; mura cittadine chiuse
   alle testate. `--chiusura` misura quanto resta: Arno 0 m², luoghi irraggiungibili 0.
2. **Ponti**: parapetti continui, niente salto nel fiume; chi vi si ritrovasse torna a riva.
3. **Difficoltà**: Facile, Normale, Difficile, Incubo.
4. **Grafica**: stile a cartone (predefinito, si può tornare al realistico), vita di strada
   (`src/game/props.cpp`), illustrazioni facoltative in `assets\arte\` (`PROMPT_IMMAGINI.md`).
5. **Inquadrature**: dialoghi, titolo, introduzione e finali ricomposti; `--scene` le fotografa.

## Salto grafico: cinque tappe, una alla volta

1. **Personaggi**: consegnata, in attesa del giudizio dell'utente. Foto prima e dopo in
   `foto\tappa1\` (non versionate).
2. **Città**: consegnata e pubblicata il 29 dicembre. Foto in `foto\tappa2\` (`confronto_viste`,
   `confronto_vicine`, `confronto_monumenti`, `dopo_viste_reale`).
3. **Texture**: consegnata e pubblicata il 29 dicembre. Foto in `foto\tappa3\` (`confronti_cartone`,
   `confronti_reale`, `prima_personaggi` e `dopo_personaggi`).
4. **Effetti**: consegnata e pubblicata il 29 dicembre. Foto in `foto\tappa4\` (`confronti`,
   `confronti_reale`).
5. **Stile cartone**: consegnata il 29 dicembre, commit solo locale. Foto in `foto\tappa5\`
   (`confronti`, una cartella per serie).

Limite: 60 fps stabili a 2560×1440 (`--tempi`, a giochi chiusi). A ogni tappa `--test` e
`--chiusura` senza errori, foto prima e dopo, commit locale.

Della tappa 1 restano: pestata, balzo, lancio in alto, passo indietro, riposo e ruggito animati a
mano; nessuna armatura a piastre con licenza adatta, quindi i pezzi nuovi sono modellati da noi;
scialle, mantelline e grembiule rigidi; volti un po' da bambola da vicino.

Della tappa 2, da sapere:

- La gente è in `src/game/crowd.cpp`: circa 5500 persone, disegnate al massimo 36 alla volta entro
  62 m. Non ha collisioni: urtata, si scansa lei (`shoveCrowd`), così non blocca nessun passaggio.
- I primi piani dei dialoghi evitano anche le persone (`Game::closeUp`), non solo i muri: nei
  ricordi la camera finiva dietro la spalla di Elia.
- Lore nuova: chi tiene accesa una fiamma si ricorda ancora chi è (`STORIA.md`).
- Restano semplici: il Camposanto, i fianchi di San Michele, la gente seduta solo su panchine e
  tavolini; da vicino certe giacche hanno le spalle un po' gonfie.

Della tappa 3, da sapere:

- Due serie di texture, 19 strati da 2048: foto (`assets\textures`, realistico) e dipinta
  (`assets\textures_dipinte`, cartone; tabella `kPaint` in `renderer.cpp`). In memoria sta solo quella
  in uso; il cambio di stile dal menu la ricarica in meno di un secondo.
- La serie dipinta si rifà con `tools\dipingi-texture.ps1` (tutta disegnata dallo script, niente da
  scaricare); `-Solo "conci,acciaio"` per pochi strati.
- I vestiti di MakeHuman nel cartone sono ridipinti sulla scheda all'avvio (`psPaint`); l'armatura ha
  bande di luce disegnate in `shaders.h`.
- Tolte le scarpe `shoes05` e `shoes06` (imitavano marchi veri) e coperto il logo di MakeHuman.
  I vecchi file restano nella cronologia pubblica di git.
- Nel realistico i cambiamenti sono piccoli: mattoni veri e trama di lino sui vestiti.
- Tempi a 2560×1440, punto peggiore (Borgo Stretto): 8,3 ms a cartone, 9,5 ms realistico.

Della tappa 4, da sapere:

- Dove stanno: `src/game/fx.cpp` (cosa schizza e quando), `src/game/scene_fx.cpp` (particelle,
  fiamme, scie, lucciole, riflessi), lo shader delle particelle e l'acqua in `shaders.h`. Le forme sono
  disegnate dallo shader, senza immagini scaricate.
- Prima quasi non si vedevano perché l'anti-aliasing temporale le cancellava e nascevano dentro i
  corpi: ora c'è la maschera `reactive` nel renderer e il punto di contatto del colpo è sulla
  superficie. La casualità degli effetti (`fxRng`) è separata da quella del gioco.
- Corretto un difetto vecchio: la lama contro un muro quasi mai faceva scintille.
- Tempi a 2560×1440: Borgo Stretto 8,9 ms a cartone e 10,3 realistico (0,6–0,7 ms più della tappa 3);
  mischia con effetti, ora misurata da `--tempi`, 7,4 ms di media (8,2 il peggiore) e 8,5 (9,3).
- Restano semplici: i riflessi dei lumi sull'Arno sono disegnati, non calcolati sulla scena; la scia di
  un fendente dall'alto, vista di fronte, è di taglio e quasi non si vede; le lucciole stanno solo su
  prati e rive.

Della tappa 5, da sapere:

- Tutto il cartone sta nei rami `toon` di `shaders.h` (`toonSky`, `toonLit`, `inkEdge`, la stampa in
  `psComposite`, occhi e pelle in `psSkinTex`) e nella serie dipinta: il realistico non cambia (15 viste
  uguali a prima, al più 1 livello su 255).
- Occhi, sopracciglia e pelle si riconoscono dal percorso della texture (`SkinPartGpu::drawn`). I centri
  delle iridi e il riquadro delle orbite sono coordinate della texture di MakeHuman.
- La stampa finale affonda i toni scuri: a persone e nemici (`moving`) `toonLit` li ripaga, altrimenti in
  controluce diventano sagome nere. Di notte le nuvole si aprono attorno alla luna.
- Da provare a mano: se i contorni lontani (ora fino a 240 m) sfarfallano muovendosi.
- Le texture tengono la luminosità media di prima, su cui sono tarate le tinte dei palazzi.
- Tempi a 2560×1440: Borgo Stretto 9,2 ms a cartone e 10,3 realistico. In quattro misure di fila fatte
  dopo aver scritto centinaia di foto il ricordo dei fuochi ha avuto un fotogramma da 12–20 ms; nelle
  dieci successive mai oltre 6,7. Causa non accertata (forse attività di sfondo di Windows).
- Restano semplici: i volti da vicino hanno ancora la forma di prima (cambiano luce, occhi e segni); i
  vestiti di MakeHuman hanno la ridipintura della tappa 3.

## Cosa resta

- Prova a mano: difficoltà diverse da Normale, stile a cartone in movimento, passaggi accanto agli
  oggetti, audio, controller, ritmo della storia.
- Le immagini di Gemini non ci sono ancora: il gioco funziona anche senza.
- La geometria della città occupa circa 1,8 GB (vertici e indici). Avvio normale, misurato sul titolo:
  4,5 GB di memoria impegnata (3,8 prima della tappa 2, 4,3 prima della 3), con un picco in
  caricamento fino a 7 GB; la scheda video ne usa circa 4 GB su 8. Si può ridurre liberando le mesh in
  RAM cella per cella durante il caricamento.
- `--shots`: alcune inquadrature dei luoghi sono ancora quelle del percorso a corridoio.

## Da sapere

- Gli oggetti di strada: o stanno sopra i 2,2 m, o sono piatti sul muro, o hanno la loro collisione e
  stanno appoggiati alla parete. Si piazzano per ultimi, lontano da lumini, persone, arene e ricordi.
- I test costruiscono molte città: liberare la geometria dopo il caricamento
  (`World::releaseGeometry`), altrimenti la memoria finisce.
- Per le cose piccole e ripetute usare `Shape::ball` (70 triangoli), non `MESH_SPHERE` (768).
- I portici di Borgo Stretto si decidono guardando se la via con quel nome passa davanti al muro,
  non dalla via più vicina: la più vicina è spesso il sentiero senza nome disegnato sotto il portico.
- Un sentiero che corre sotto un portico non deve generare un voltone (`porticoWalk` in `town.cpp`),
  o il soffitto del voltone taglia gli archi.

## Come si prova

```
cmd /c "D:\Soulslike\build.bat nopause"
build\Vespro.exe --test <cartella>        (report: test_report.txt, uscita 0 = tutto superato)
build\Vespro.exe --chiusura <cartella>    (dove si arriva a piedi)
build\Vespro.exe --scene <cartella>       (titolo, introduzione, dialoghi, finali)
build\Vespro.exe --ricordi <cartella>     (i quattro ricordi giocati e fotografati)
build\Vespro.exe --citta <cartella> 45    (le posizioni delle foto sono in citta.log)
build\Vespro.exe --personaggi <cartella>
build\Vespro.exe --effetti <cartella>     (colpi, fuoco, Arno, lucciole; VESPRO_REALE=1 per il realistico)
build\Vespro.exe --tempi <cartella>       (solo con altri giochi chiusi)
build\Vespro.exe --monumenti <cartella>   (con viste.txt: righe "nome ex ey ez tx ty tz")
```
