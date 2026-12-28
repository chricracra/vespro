// I testi della storia. La trama completa (con i colpi di scena) e in docs/STORIA.md.
#include "story.h"

const NoteText& noteText(int id) {
    static const NoteText notes[NT_COUNT] = {
        {"Registro del laboratorio",
         "Prova n. 1 del Pendolo Isocrono. Obiettivo: riportare il laboratorio indietro di sessanta secondi. Nessun rischio "
         "per la popolazione. — Prof.ssa M. Ghelardi. Sotto, a penna: «Elia controlla la destinazione. Mi fido di lui.»"},
        {"Volantino della Luminara",
         "Luminara di San Ranieri. La sera del 16 giugno migliaia di lumini disegnano i palazzi sull'Arno. Fuochi "
         "d'artificio dal Ponte di Mezzo alle ore 21:15. Si raccomanda di tenere per mano i bambini sui Lungarni."},
        {"Verbale del 16 giugno 2019",
         "Ore 21:17. Una bambina di otto anni cade in Arno dal Lungarno Gambacorti. Testimoni riferiscono che un uomo con "
         "un'armatura del Gioco del Ponte si è tuffato dietro di lei. Ricerche sospese dopo sei giorni. Nessuno dei due è "
         "stato ritrovato."},
        {"Disegno di Nina",
         "Una torre storta con un sole in cima. Due figure si tengono per mano: una grande e una piccola. Sotto, in "
         "stampatello: IO E ELIA GUARDIAMO I FUOCHI. NON MI LASCI."},
        {"Targa di Kinzica",
         "«Nell'anno 1004, di notte, Kinzica de' Sismondi vide le navi risalire l'Arno e diede l'allarme, salvando Pisa.» "
         "Così la leggenda. Sotto, qualcuno ha graffiato: E SE NESSUNO L'AVESSE AIUTATA?"},
        {"Messaggio di Marta Ghelardi",
         "«Elia, se mi senti... qualcuno ha cambiato la destinazione nove secondi prima dell'avvio. Non mi importa chi. "
         "Ascolta: il Pendolo non deve toccare un momento che qualcuno ricorda con tanto dolore. Ci si aggrappa. Non lo "
         "lascerà più andare, se non glielo...» Il messaggio si ripete da capo."},
        {"Lapide della Muda",
         "«Qui, nell'anno 1289, morirono di fame il conte Ugolino della Gherardesca, i figli Gaddo e Uguccione e i nipoti "
         "Nino detto il Brigata e Anselmuccio.» Sotto, i versi di Dante dal trentatreesimo canto dell'Inferno."},
        {"Le tacche",
         "Il muro è coperto di tacche a gruppi di cinque. Le ultime sono fresche, incise con la punta di una spada come la "
         "tua. Accanto, nella tua grafia: 311. STAVOLTA GUARDA LEI, NON I FUOCHI."},
        {"Taccuino di Galileo",
         "Duomo, 1583. La lampada oscilla: che la spinta sia grande o piccola, il tempo è lo stesso. Dunque non serve "
         "spingere forte. Serve spingere nel momento giusto."},
        {"Lettera al prossimo me",
         "Sei me, quindi non ti mentirò. La sentirai chiamare dall'acqua. Non è lei: è il ricordo che si muove. Lei è nel "
         "2019, e aspetta qualcuno che pesi abbastanza poco da riportarla su."},
    };
    return notes[id >= 0 && id < NT_COUNT ? id : 0];
}

static const char* const ELIA = "Elia";
static const char* const GAL = "Galileo";
static const char* const KIN = "Kinzica";
static const char* const CONTE = "Il Conte";
static const char* const PEND = "Il Pendente";
static const char* const LOG = "Terminale del laboratorio";

Dialog makeDialog(int id, const StoryState& s, int region) {
    Dialog d;
    d.id = id;
    switch (id) {
    case DLG_AWAKE:
        d.lines = {
            {GAL, "Piano, piano. Se ti alzi di scatto il sangue va dove gli pare, e di solito non dove serve."},
            {ELIA, "Chi sei? Perché è tutto fermo?"},
            {GAL, "Domande alla rinfusa. Rispondo in ordine. Sei a Pisa. Sono le ventuno e diciassette. E sono le ventuno e diciassette da parecchio tempo."},
            {ELIA, "Il Pendolo..."},
            {GAL, "La vostra bella macchina, sì. Si è rotta, e rompendosi ha rovesciato i secoli uno dentro l'altro come un cassetto."},
            {GAL, "Io, per esempio, dovrei essere morto da quasi quattrocento anni. E invece eccomi: ventisei anni, professore allo Studio di Pisa, ottima capigliatura."},
            {ELIA, "Galileo Galilei."},
            {GAL, "Quello giovane, non quello dei libri. Vedi quella gente che barcolla? Non sono mostri: sono pisani a cui è stato tolto il tempo. Scordati. Ce l'hanno con chi ancora ricorda."},
            {GAL, "Va' verso l'Arno. E quando vedi un lumino che non si consuma, fermati: lì il pendolo ti tiene. Se muori, ti riporta indietro. Non chiedermi quante volte."},
        };
        break;
    case DLG_GALILEO:
        if (region == 0) {
            d.lines = {
                {GAL, "La Torre la vedi? Ha sempre penduto. Stasera pende un poco di più. Se ti va, conta i gradi: io l'ho fatto, e non mi è piaciuto."},
                {GAL, "Sul Ponte di Mezzo c'è un coso grosso che crede di giocare ancora il Gioco del Ponte. Tu non giocare: vinci."},
            };
        } else if (region == 1) {
            d.lines = {{GAL, "Il conte Ugolino è murato in quella torre dal milleduecentottantanove. Nessuno gli ha detto che può smettere di avere fame."}};
            if (!s.hasNote(NT_LAPIDE))
                d.lines.push_back({GAL, "Se vuoi parlargli da uomo a uomo, leggi prima la lapide in piazza. Un padre si riconosce dai nomi che ricorda."});
        } else {
            d.lines = {
                {GAL, "Il Battistero ha un'eco che tiene le note per dodici secondi. Stasera ne tiene una da dodici anni."},
                {GAL, "Ultimo consiglio da scienziato: il pendolo non distingue una spinta forte da una gentile. Tu sì. Usala, quella differenza."},
            };
        }
        break;
    case DLG_KINZICA:
        d.lines = {
            {KIN, "Tu! Con quell'armatura buffa! Sei pisano?"},
            {ELIA, "Credo di sì. Stasera non sono sicuro di niente."},
            {KIN, "Sono Kinzica de' Sismondi. Le navi risalgono il fiume e la città dorme. Devo suonare la campana di guardia."},
            {KIN, "Ma arrivano questi senza volto, e ogni volta mi fermano a un passo dalla corda. Ogni volta."},
        };
        d.options = {{"«Ti copro io: suona quella campana.»", 1, true}, {"«Non c'è tempo. Devo andare.»", 2, true}};
        break;
    case DLG_KINZICA_HELP:
        d.lines = {{KIN, "Tienili lontani! Poche bracciate di corda e li sveglio tutti!"}};
        break;
    case DLG_KINZICA_GO:
        d.lines = {
            {KIN, "Allora va'. E non voltarti, se non vuoi vedere cosa divento."},
            {"", "Corri verso il ponte. Dietro di te, la corda della campana resta immobile. (+600 echi)"},
        };
        break;
    case DLG_KINZICA_THANKS:
        d.lines = {
            {KIN, "Senti? Mezza città dorme ancora, ma adesso sa che deve svegliarsi."},
            {KIN, "Chi suona una campana non aspetta che qualcuno venga a salvarlo. Ricordatelo, quando toccherà a te."},
            {KIN, "Prendi: luce di Luminara. E quando i tuoi giganti alzeranno la testa, le mie frecce ci saranno."},
            {"", "Ottieni una fiala in più. Kinzica ti sosterrà contro i guardiani."},
        };
        break;
    case DLG_SABOTAGE:
        d.lines = {
            {LOG, "REGISTRO ISOCRONO — Prova 1. Destinazione programmata: meno 00:01:00."},
            {LOG, "21:16:51 — Destinazione modificata: 16/06/2019, 21:17:00. Autorizzazione: BANDINI.E."},
            {ELIA, "No. Non è possibile. Io non..."},
            {GAL, "Chi cambia destinazione a una macchina del tempo di solito ha un buon motivo. Il tuo, credo, aveva otto anni."},
            {ELIA, "Nina. Mia sorella. La Luminara di dodici anni fa."},
            {ELIA, "Le ho lasciato la mano per guardare i fuochi."},
        };
        break;
    case DLG_COUNT:
        d.lines = {
            {CONTE, "Basta... basta. Hai mani che colpiscono forte, figliolo."},
            {CONTE, "Sono Ugolino della Gherardesca. Mi chiusero in quella torre con i miei ragazzi e gettarono la chiave in Arno. Da allora ho una fame che non finisce."},
            {CONTE, "La notte li chiamo, ma non ricordo più come. Se tu lo sai, forse questa fame trova pace. Se no, prendila tu: a qualcosa ti servirà."},
        };
        d.options = {
            {s.hasNote(NT_LAPIDE) ? "«Gaddo. Uguccione. Nino. Anselmuccio.»" : "Non conosci i nomi (cerca la lapide in piazza)", 1,
             s.hasNote(NT_LAPIDE)},
            {"Prendi la sua fame  (danni +20%)", 2, true},
            {"«Devo pensarci.»", 0, true},
        };
        break;
    case DLG_COUNT_NAMES:
        d.lines = {
            {CONTE, "...Gaddo. Anselmuccio. Sì. Sì, eccoli."},
            {CONTE, "Quando quello che sei stato ti sbarrerà la strada, io lo terrò. Una volta sola. Come tengo loro."},
            {CONTE, "E se mai ti getti in quell'acqua, ascolta un vecchio: togliti il ferro. Il ferro va a fondo."},
        };
        break;
    case DLG_COUNT_HUNGER:
        d.lines = {
            {CONTE, "Allora mangia. E che ti basti."},
            {"", "Qualcosa di freddo ti entra nelle braccia. Colpisci più forte. Ti senti più vuoto."},
        };
        break;
    case DLG_CONFESS:
        d.lines = {
            {GAL, "Fermati un momento. Devo dirti una cosa, e stavolta la dico intera."},
            {GAL, "Le tacche sul muro della Muda sono tue."},
            {ELIA, "Trecentoundici..."},
            {GAL, "Trecentododici, con stasera. Trecentododici volte ti ho visto arrivare. A volte più avanti di qui. Mai abbastanza."},
            {GAL, "Ogni giro torni indietro, perdi la memoria e ricominci. E ogni giro il mondo si guasta di un altro dito."},
            {ELIA, "E tu lo sapevi. Dall'inizio."},
            {GAL, "Le prime volte te lo dicevo subito. Ti sedevi per terra e non ti rialzavi più. Ho imparato. Mi dispiace."},
            {GAL, "Stavolta però ho rifatto i conti. C'è un'oscillazione, una sola, che può portare di là una persona e non riportarla."},
        };
        d.options = {{"«Dimmi tutto.»", 1, true}, {"Spegni la sua lampada  (tempra +3)", 2, true}};
        break;
    case DLG_CONFESS_LISTEN:
        d.lines = {
            {GAL, "Nel punto più basso il pendolo corre di più e pesa di più. Lì, ai piedi della Torre, si può saltare nelle ventuno e diciassette di allora."},
            {GAL, "Ma da lì non si risale. Chi salta resta. Pensaci bene, e poi smetti di pensarci: è tutto quello che so sulle decisioni."},
        };
        break;
    case DLG_CONFESS_SNUFF:
        d.lines = {
            {GAL, "Capisco. L'hai fatto anche l'ultima volta, sai?"},
            {GAL, "E allora buio. Buona fortuna, ragazzo."},
            {"", "La lampada si spegne. Il tempo che vi restava dentro diventa tuo."},
        };
        break;
    case DLG_PENDENTE:
        d.lines = {
            {PEND, "Sei in anticipo. Di solito arrivi più stanco."},
            {ELIA, "Quella voce..."},
            {PEND, "È la tua, trecento giri fa. Ero quello che non si arrendeva."},
            {PEND, "Poi ho capito che non la salvi. La tieni. Finché il pendolo resta qui, Nina non ha mai finito di cadere. È tra un battito e l'altro. Viva."},
            {ELIA, "Ferma."},
            {PEND, "Viva. Vieni, allora. Fammi vedere se sei migliore di me."},
        };
        break;
    case DLG_FINAL:
        d.lines = {
            {PEND, "...Te la ricordi, la sua mano? Io non me la ricordo più."},
            {"", "Ai piedi della Torre il Pendolo oscilla piano. Aspetta te."},
        };
        d.options = {
            {"Ferma il Pendolo", FINAL_STOP, true},
            {"Fallo oscillare ancora", FINAL_SWING, true},
            {s.giftPossible() ? "Togliti l'armatura e tuffati" : "Qualcosa ancora ti sfugge...", FINAL_DIVE, s.giftPossible()},
            {"«Non ancora.»", 0, true},
        };
        break;
    default:
        break;
    }
    return d;
}

Ending resolveEnding(const StoryState& s, int finalChoice) {
    if (finalChoice == FINAL_SWING) return END_CYCLE;
    if (finalChoice == FINAL_DIVE && s.giftPossible()) return END_GIFT;
    // Senza la memoria del Conte e senza la luce di Galileo resta troppo poco di umano per tornare.
    return s.count == CT_HUNGER && s.galileo == GL_SNUFF ? END_STONE : END_MEMORY;
}

const char* endingName(Ending e) {
    switch (e) {
    case END_MEMORY: return "La Memoria";
    case END_STONE: return "La Pietra";
    case END_CYCLE: return "Il Ciclo";
    case END_GIFT: return "Il Dono";
    default: return "";
    }
}

std::vector<std::string> endingLines(Ending e, const StoryState& s) {
    std::vector<std::string> v;
    switch (e) {
    case END_MEMORY:
        v = {"Il Pendolo si ferma.", "Alle 21:18 la Luminara riprende a bruciare, e i lumini cominciano a consumarsi.",
             "Nessuno ricorda i mostri. Tu sì.", "Nina non torna. Accendi un lumino per lei e lasci che l'Arno lo porti via."};
        if (s.kinzica == KZ_HELPED) v.push_back("In via San Martino, la statua di Kinzica sembra sorriderti.");
        if (s.count == CT_NAMES) v.push_back("Ai piedi della Torre della Muda qualcuno ha lasciato un pane.");
        break;
    case END_STONE:
        v = {"Il Pendolo si ferma. La città torna.", "Tu no.",
             "La fame del Conte e il buio della lampada ti hanno lasciato troppo poco di umano.",
             "I turisti fotografano una strana statua in armatura ai piedi della Torre.", "Nessuno sa chi sia. Nemmeno tu."};
        break;
    case END_CYCLE:
        v = {"Spingi ancora il Pendolo.", "La Torre si inclina di un altro grado.",
             "«Questa volta la salvo.» Lo dici come l'hai detto trecentododici volte.", "Giro 313."};
        if (s.galileo != GL_SNUFF) v.insert(v.begin() + 3, "Galileo non ti ferma. Incide un'altra tacca.");
        break;
    case END_GIFT:
        v = {"Ti togli l'armatura, un pezzo alla volta. Il ferro resta sulle pietre.",
             "Ti tuffi nelle 21:17 del 16 giugno 2019.", "L'acqua è scura. Una mano piccola afferra la tua. Non la lasci.",
             "Per un istante, sopra di te, la Torre è perfettamente dritta.",
             "Pisa, 2031. Sul Lungarno un uomo senza nome guarda un ragazzo e sua sorella accendere un lumino insieme.",
             "La Torre pende ancora. Va bene così."};
        break;
    default:
        break;
    }
    return v;
}

const std::vector<IntroShot>& introShots() {
    static const std::vector<IntroShot> shots = {
        // Le prime due sono vedute della citta; quelle del laboratorio sono relative alla macchina (+x lungo l'Arno, +z verso il fiume).
        {{34, 17.0f, -6}, {-6, 12.0f, -8}, {-140, 6, -24}, {-190, 5, -26}, 6.0f, "", "Pisa, 16 giugno 2031. La sera della Luminara.", INTRO_CITY},
        {{-34, 4.0f, -84}, {-28, 7.0f, -62}, {0, 18, 0}, {0, 28, 0}, 5.5f, "", "Sotto la città, la squadra della professoressa Ghelardi accende per la prima volta il Pendolo Isocrono.", INTRO_TOWER},
        {{10, 4.5f, 9}, {6, 3.2f, 5}, {0, 2.2f, 0}, {0, 2.2f, 0}, 5.5f, "Ghelardi", "«Prova numero uno. Si torna indietro di sessanta secondi. Niente di più.»", INTRO_LAB},
        {{4, 2.4f, -5}, {3, 2.2f, -3.5f}, {0, 2.0f, 0}, {0, 2.3f, 0}, 4.5f, "Ghelardi", "«Elia, destinazione confermata?»", INTRO_LAB},
        {{3.1f, 2.05f, -1.5f}, {2.7f, 2.0f, -1.3f}, {0, 2.1f, 0}, {0, 2.2f, 0}, 3.0f, "Elia", "«...Confermata.»", INTRO_LAB},
        {{8, 3.5f, 5}, {13, 6.0f, 8}, {0, 2.5f, 0}, {0, 3.0f, 0}, 3.6f, "", "21:17", INTRO_LAB},
        {{3.8f, 1.1f, 2.2f}, {4.4f, 2.0f, 1.2f}, {0, 0.4f, 0}, {0.6f, 1.0f, -0.2f}, 5.0f, "", "Quando riapri gli occhi, tutti gli orologi della città segnano ancora le 21:17.", INTRO_ELIA},
    };
    return shots;
}
