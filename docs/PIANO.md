# Piano di lavoro — VESPRO, L'Ora Pendente

Richiesta dell'utente (27/12/2026): nuova ambientazione a Pisa con storia mozzafiato (macchina del
tempo rotta, mondo reale corrotto e pieno di mostri), colpi di scena, scelte che influiscono sul
finale e sul gioco; **poi, finita la scrittura, migliorare la grafica in modo definitivo** (modelli
con scheletro, animazioni registrate, ambienti dettagliati). Il peso su disco non è un problema (i
fotogrammi e la memoria video sì: 60 fps a 2560×1440 su RTX 3070 8 GB).

Trama, scelte e finali: `docs/STORIA.md`. Salvataggi: `%LOCALAPPDATA%\Vespro\`. Backup: `backup\v1`
(prima bozza), `backup\v2` (tecniche + grafica PBR, vecchia ambientazione).

Riferimento prestazioni (2560×1440, somma dei passaggi GPU): v2 brughiera ≈ 4,3 ms, boss ≈ 3,1 ms;
v3 (Pisa, 28/12/2026) Lungarno ≈ 3,2 ms, boss finale ≈ 3,5 ms.

## Fase A — Storia e Pisa, completamente giocabile (con la grafica attuale)

- [x] Sistema storia (`src/game/story.*`): flag, scelte, dialoghi, frammenti/Diario, salvataggio
- [x] NPC fuori da `actors` (indice >= 1 = nemico); derivati dai flag, perché `spawnActors()` gira a
      ogni riposo/morte; mantelli NPC in slot propri
- [x] Scelta dopo un guardiano morto ma non ancora fatta: riproporla (niente blocchi)
- [x] Mondo di Pisa lungo lo stesso asse +Z (stesse arene/lanterne/collisioni logiche):
      z -8..104 Corso e Lungarno; arena 1 (0,126) Ponte di Mezzo sull'Arno; z 148..236 Borgo Stretto
      e Piazza dei Cavalieri; arena 2 (0,256) corte della Muda; z 278..364 Piazza dei Miracoli;
      arena 3 (0,384) ai piedi della Torre; Torre pendente lungo X in fondo (IA_BELL = sua campana)
- [x] Terreno piatto (via rilievi, roccia, montagne, torri sullo sfondo, tombe, alberi secchi);
      bordi chiusi da facciate; erba solo sul prato dei Miracoli; segni del presente (auto, lampioni,
      transenne); rottami del Pendolo alla partenza
- [x] Intro (cinematica), finali, nomi di regioni/lanterne/nemici/guardiani/avvisi/titolo
- [x] `newGame()` non entra più direttamente in M_PLAY: adeguare testInput, bot, --shots,
      --tecniche, --motion
- [x] Test: ogni combinazione di flag dà un solo finale con testo; salvataggio a metà scelta; il bot
      completa ogni finale. Caratteri È « » … — nel font
- [x] Screenshot di ogni regione e finale; backup `backup\v3` (28/12/2026: --test 0 errori)

## Fase B — Grafica definitiva (consegnata il 28/12/2026, backup v6)

Stato: corpi MakeHuman CC0 con armature/tonache/statue procedurali sugli stessi pesi; camminata e
corsa CMU (solo disegno, `src/game/gait.cpp`); facciate, auto, lampioni e monumenti rifatti; ombre con
penombra; prato; minuteria oltre 75 m scartata e geometria a celle. **Restano:** misurare le
prestazioni a 1440p (mai fatto con la grafica nuova), provare a mano, animazioni registrate per
attacchi/schivate, volti, sfarfallio in movimento delle stecche delle persiane (mai verificato).

L'elenco sotto è il piano originale, tenuto per i criteri.

La prova su un personaggio è **Elia, armatura compresa**: quasi tutti i nemici importanti sono
corazzati, quindi un corpo nudo ben fatto non dimostrerebbe nulla.

- [ ] Ricerca (a tempo) di un'armatura CC0, licenza controllata pagina per pagina; ripiego: piastre e
      tuniche ricavate dalla mesh del corpo (regioni scostate lungo le normali, spessore, bordi, stessi
      pesi)
- [ ] Corpo MakeHuman CC0 (niente codice AGPL), geometria di aiuto di base.obj per vestiti e pesi
- [ ] Rimessa in posa una volta sola sullo `Skeleton` di riposo, con correzione di lunghezza per osso:
      la mano deve finire dove la mette `evalPose`, altrimenti la spada galleggia
- [ ] Controllare unità e mano della mesh (sistema sinistrorso, vettori riga; CULL_NONE nasconde le
      facce invertite: verificare normali e ossa destra/sinistra)
- [ ] Triplanare su posizione e normale di posa, non animate
- [ ] TAA: se il G-buffer ha velocità per oggetto serve la palette del fotogramma prima; altrimenti
      controllare le scie sui colpi veloci
- [ ] Da conservare: cadute simulate, attacco dei mantelli, dissolvenza, bagliore di carica, tinta per
      tipo, tre cascate d'ombra
- [ ] Simulazione intatta: `--test` passa senza mesh e con la stessa portata; il mocap non tocca mai
      `weaponSegment`
- [ ] Il vecchio corpo resta come opzione grafica (e serve per i confronti A/B)
- [ ] Mocap CMU solo per locomozione, attesa, NPC: non è CC0, leggerne i termini e citarli in CREDITI

**Criteri di accettazione:** confronti A/B dalla camera di gioco per attesa, corsa, schivata, attacco,
parata, seduto al lumino e morte; il nuovo deve essere nettamente meglio in tutti, senza spalle o
gomiti schiacciati né spada staccata. Costo GPU con circa 15 personaggi a 1440p. Poi **consultare
l'advisor** prima di importare altro.

Dopo il personaggio:

- [ ] Modelli Poly Haven con UV e texture proprie, compresse (BC) e con budget di memoria video
- [ ] Kit romanico procedurale (colonne, archi, loggiati, marmo a fasce) per Torre, Duomo,
      Battistero; acqua vera per l'Arno; ombre morbide, profondità di campo, colore per regione
- [ ] `tools/fetch-assets.ps1` e `assets/CREDITI.txt` aggiornati
