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
static const char* const NINA = "Nina";
static const char* const ROSA = "Rosa";
static const char* const BRUNO = "Bruno";
static const char* const ADA = "Ada";
static const char* const TOM = "Tommaso";
static const char* const MARTA = "Marta (radio)";

namespace {
struct Radio {
    int chapter;   // 0 prima del Campione, 1 i pesi, 2 verso il Conte, 3 verso la Torre
    const char* text;
};
const Radio kRadio[] = {
    {0, "«Il Pendolo ha spostato la città di qualche metro. Se una porta non c'è più, stavolta non è colpa tua.»"},
    {0, "«La prima cosa che hai rotto in laboratorio è stata la mia tazza. Aggiusta il tempo e siamo pari.»"},
    {0, "«Quelli che barcollano erano in strada per vedere i fuochi. Se puoi, vai piano con loro. Se non puoi, picchia forte.»"},
    {0, "«Se trovi qualcosa da mangiare, mangia. Le fiale non contano come cena.»"},
    {1, "«La Spina la smontarono pietra per pietra e la rimontarono più in alto, contro le piene. Anche le chiese scappano dall'acqua.»"},
    {1, "«Il tuo badge segna trecentododici accessi al laboratorio. Ti ho assunto sei mesi fa. Qualcosa non torna.»"},
    {1, "«Mia figlia... no, aspetta. Io non ho figlie. Scusa. Mi è venuta in mente una bambina che conta.»"},
    {1, "«Quando torna tutto normale ti offro una cecìna. Con tanto pepe. È un ordine.»"},
    {1, "«Elia, come si chiama il ponte, quello di mezzo? ...Appunto. Di Mezzo. Scusa.»"},
    {1, "«Ti ho mai detto che mi ricordi me da giovane? Testardo, disordinato, e convinto che tutto si possa rifare.»"},
    {2, "«Ho riletto il registro tre volte. La terza c'era scritto il mio nome, e non l'ho riconosciuto.»"},
    {2, "«Tienila a mente, la faccia di tua sorella. Io sto perdendo le facce, una alla volta.»"},
    {2, "«Ho scritto sul braccio: ELIA, PENDOLO, NON SPEGNERE. Se ti sembra poco professionale, hai ragione.»"},
    {3, "«Sei vicino. La Torre la sento vibrare fin qui, dentro le orecchie.»"},
    {3, "«Se non rispondo subito, non preoccuparti. Cerco le parole. Sono tutte lì, in fondo.»"},
    // In fondo, perche il numero di ogni messaggio sta nei salvataggi.
    {0, "«Vedi gente ferma coi lumini? Finché tengono accesa una fiamma si ricordano chi sono. Resta con loro, se ti senti perso.»"},
};
}  // namespace

int nextRadio(const StoryState& s, int chapter) {
    constexpr int kFolk = (int)(sizeof(kRadio) / sizeof(kRadio[0])) - 1;   // la gente col lumino: la seconda cosa che dice
    if (chapter == 0 && s.radio != 0 && !((s.radio >> kFolk) & 1u)) return kFolk;
    for (int i = 0; i < (int)(sizeof(kRadio) / sizeof(kRadio[0])); i++)
        if (kRadio[i].chapter == chapter && !((s.radio >> i) & 1u)) return i;
    return -1;
}

const char* radioText(int id) { return kRadio[id].text; }

Dialog makeDialog(int id, const StoryState& s, int region) {
    Dialog d;
    d.id = id;
    switch (id) {
    case DLG_AWAKE:
        d.lines = {
            {GAL, "Piano, piano. Se ti alzi di scatto il sangue va dove gli pare, e di solito non dove serve.", MOOD_SMILE},
            {ELIA, "Chi sei? Perché è tutto fermo?", MOOD_SURPRISE},
            {GAL, "Domande alla rinfusa. Rispondo in ordine. Sei a Pisa. Sono le ventuno e diciassette. E sono le ventuno e diciassette da parecchio tempo.", MOOD_SMILE},
            {ELIA, "Il Pendolo...", MOOD_SAD},
            {GAL, "La vostra bella macchina, sì. Si è rotta, e rompendosi ha rovesciato i secoli uno dentro l'altro come un cassetto.", MOOD_SAD},
            {GAL, "Io, per esempio, dovrei essere morto da quasi quattrocento anni. E invece eccomi: ventisei anni, professore allo Studio di Pisa, ottima capigliatura.", MOOD_SMILE},
            {ELIA, "Galileo Galilei.", MOOD_SURPRISE},
            {GAL, "Quello giovane, non quello dei libri. Vedi quelli che barcollano? Non sono mostri: sono pisani che hanno scordato chi erano. Scordati.", MOOD_SMILE},
            {GAL, "Quelli coi lumini li lasciano in pace, perché stanno lì ad aspettare. Tu no: tu vai a rimettere in moto l'orologio. E a loro, ricordare fa male.", MOOD_SAD},
            {GAL, "Va' verso l'Arno. E quando vedi un lumino che non si consuma, fermati: lì il pendolo ti tiene. Se muori, ti riporta indietro. Non chiedermi quante volte."},
            {MARTA, "«...Elia? Sono Marta. Se mi senti, premi due volte il pulsante. Non c'è un pulsante, scherzavo. Ti sento camminare. Cammina.»"},
        };
        break;
    case DLG_GALILEO:
        if (region == 0) {
            d.lines = {
                {GAL, "La Torre la vedi? Ha sempre penduto. Stasera pende un poco di più. Se ti va, conta i gradi: io l'ho fatto, e non mi è piaciuto.", MOOD_SMILE},
                {GAL, "Sul Ponte di Mezzo c'è un coso grosso che crede di giocare ancora il Gioco del Ponte. Tu non giocare: vinci.", MOOD_SMILE},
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
            {KIN, "Tu! Con quell'armatura buffa! Sei pisano?", MOOD_SURPRISE},
            {ELIA, "Credo di sì. Stasera non sono sicuro di niente.", MOOD_SAD},
            {KIN, "Sono Kinzica de' Sismondi. Le navi risalgono il fiume e la città dorme. Devo suonare la campana di guardia."},
            {KIN, "Ma arrivano questi senza volto, e ogni volta mi fermano a un passo dalla corda. Ogni volta.", MOOD_SAD},
        };
        d.options = {{"«Ti copro io: suona quella campana.»", 1, true}, {"«Non c'è tempo. Devo andare.»", 2, true}};
        break;
    case DLG_KINZICA_HELP:
        d.lines = {{KIN, "Tienili lontani! Poche bracciate di corda e li sveglio tutti!", MOOD_ANGRY}};
        break;
    case DLG_KINZICA_GO:
        d.lines = {
            {KIN, "Allora va'. E non voltarti, se non vuoi vedere cosa divento.", MOOD_SAD},
            {"", "Corri verso il ponte. Dietro di te, la corda della campana resta immobile. (+600 echi)"},
        };
        break;
    case DLG_KINZICA_THANKS:
        d.lines = {
            {KIN, "Senti? Mezza città dorme ancora, ma adesso sa che deve svegliarsi.", MOOD_SMILE},
            {KIN, "Chi suona una campana non aspetta che qualcuno venga a salvarlo. Ricordatelo, quando toccherà a te.", MOOD_SMILE},
            {KIN, "Prendi: luce di Luminara. E quando i tuoi giganti alzeranno la testa, le mie frecce ci saranno.", MOOD_SMILE},
            {"", "Ottieni una fiala in più. Kinzica ti sosterrà contro i guardiani."},
        };
        break;
    case DLG_SABOTAGE:
        d.lines = {
            {LOG, "REGISTRO ISOCRONO — Prova 1. Destinazione programmata: meno 00:01:00."},
            {LOG, "21:16:51 — Destinazione modificata: 16/06/2019, 21:17:00. Autorizzazione: BANDINI.E."},
            {ELIA, "No. Non è possibile. Io non...", MOOD_PAIN},
            {GAL, "Chi cambia destinazione a una macchina del tempo di solito ha un buon motivo. Il tuo, credo, aveva otto anni.", MOOD_SAD},
            {ELIA, "Nina. Mia sorella. La Luminara di dodici anni fa.", MOOD_SAD},
            {ELIA, "Le ho lasciato la mano per guardare i fuochi.", MOOD_PAIN},
            {MARTA, "«Elia, ti sento male. Ascoltami: il Pendolo si regge su tre contrappesi, e l'esplosione li ha sparsi per la città.»"},
            {MARTA, "«La Promessa è oltre la Spina, a San Paolo a Ripa. Il Ferro è alla Cittadella. Le Voci... c'è un forno, alle Vettovaglie, che suona come una campana.»"},
            {MARTA, "«Nell'ordine che vuoi. E Elia: qualunque cosa tu abbia fatto, adesso mi servi intero.»"},
        };
        break;
    case DLG_COUNT:
        d.lines = {
            {CONTE, "Basta... basta. Hai mani che colpiscono forte, figliolo.", MOOD_PAIN},
            {CONTE, "Sono Ugolino della Gherardesca. Mi chiusero in quella torre con i miei ragazzi e gettarono la chiave in Arno. Da allora ho una fame che non finisce.", MOOD_SAD},
            {CONTE, "La notte li chiamo, ma non ricordo più come. Se tu lo sai, forse questa fame trova pace. Se no, prendila tu: a qualcosa ti servirà.", MOOD_SAD},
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
            {CONTE, "...Gaddo. Anselmuccio. Sì. Sì, eccoli.", MOOD_SAD},
            {CONTE, "Quando quello che sei stato ti sbarrerà la strada, io lo terrò. Una volta sola. Come tengo loro."},
            {CONTE, "E se mai ti getti in quell'acqua, ascolta un vecchio: togliti il ferro. Il ferro va a fondo.", MOOD_SAD},
        };
        break;
    case DLG_COUNT_HUNGER:
        d.lines = {
            {CONTE, "Allora mangia. E che ti basti.", MOOD_ANGRY},
            {"", "Qualcosa di freddo ti entra nelle braccia. Colpisci più forte. Ti senti più vuoto."},
        };
        break;
    case DLG_CONFESS:
        d.lines = {
            {GAL, "Fermati un momento. Devo dirti una cosa, e stavolta la dico intera.", MOOD_SAD},
            {GAL, "Le tacche sul muro della Muda sono tue.", MOOD_SAD},
            {ELIA, "Trecentoundici...", MOOD_SURPRISE},
            {GAL, "Trecentododici, con stasera. Trecentododici volte ti ho visto arrivare. A volte più avanti di qui. Mai abbastanza.", MOOD_SAD},
            {GAL, "Ogni giro torni indietro, perdi la memoria e ricominci. E ogni giro il mondo si guasta di un altro dito.", MOOD_SAD},
            {ELIA, "E tu lo sapevi. Dall'inizio.", MOOD_ANGRY},
            {GAL, "Le prime volte te lo dicevo subito. Ti sedevi per terra e non ti rialzavi più. Ho imparato. Mi dispiace.", MOOD_SAD},
            {GAL, "Stavolta però ho rifatto i conti. C'è un'oscillazione, una sola, che può portare di là una persona e non riportarla."},
        };
        d.options = {{"«Dimmi tutto.»", 1, true}, {"Spegni la sua lampada  (tempra +3)", 2, true}};
        break;
    case DLG_CONFESS_LISTEN:
        d.lines = {
            {GAL, "Nel punto più basso il pendolo corre di più e pesa di più. Lì, ai piedi della Torre, si può saltare nelle ventuno e diciassette di allora."},
            {GAL, "Ma da lì non si risale. Chi salta resta. Pensaci bene, e poi smetti di pensarci: è tutto quello che so sulle decisioni.", MOOD_SAD},
        };
        break;
    case DLG_CONFESS_SNUFF:
        d.lines = {
            {GAL, "Capisco. L'hai fatto anche l'ultima volta, sai?", MOOD_SAD},
            {GAL, "E allora buio. Buona fortuna, ragazzo.", MOOD_SAD},
            {"", "La lampada si spegne. Il tempo che vi restava dentro diventa tuo."},
        };
        break;
    case DLG_PENDENTE:
        d.lines = {
            {PEND, "Sei in anticipo. Di solito arrivi più stanco."},
            {ELIA, "Quella voce...", MOOD_SURPRISE},
            {PEND, "È la tua, trecento giri fa. Ero quello che non si arrendeva."},
            {PEND, "Poi ho capito che non la salvi. La tieni. Finché il pendolo resta qui, Nina non ha mai finito di cadere. È tra un battito e l'altro. Viva."},
            {ELIA, "Ferma.", MOOD_ANGRY},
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
    // ---------------- I ricordi del 2019
    case DLG_P_START:
        d.lines = {
            {"", "16 giugno 2019, la sera di San Ranieri. Hai quindici anni e avresti preferito restare a casa."},
            {NINA, "Eli! Eli, guarda! Le finestre sono fatte di luce!", MOOD_SURPRISE},
            {ELIA, "Sono lumini, Nina. Li mettono tutti gli anni."},
            {NINA, "Sì, ma quest'anno li ho contati. Dalla fermata dell'autobus a qui sono duecentoquattro.", MOOD_SMILE},
            {ELIA, "Li hai contati tutti?", MOOD_SURPRISE},
            {NINA, "Quasi. Poi uno si è spento e ho ricominciato.", MOOD_SMILE},
            {NINA, "Andiamo da Rosa! Ha detto che mi tiene il lumino più bello.", MOOD_SMILE},
        };
        break;
    case DLG_P_ROSA:
        d.lines = {
            {ROSA, "Eccola, la mia contatrice! A quanti siamo, stasera?", MOOD_SMILE},
            {NINA, "Trecentododici. Quando arrivi a trecentododici puoi ricominciare.", MOOD_SMILE},
            {BRUNO, "Dé, e chi l'ha deciso?", MOOD_SURPRISE},
            {NINA, "Io.", MOOD_SMILE},
            {ROSA, "Allora tieni. Questo è per te. E questo è per chi stasera ti tiene per mano.", MOOD_SMILE},
            {BRUNO, "Tienila stretta, bimbo. Fra poco alle spallette non si passa.", MOOD_SMILE},
            {ELIA, "Sì, sì."},
            {"", "Rosa ti mette in mano il secondo lumino. È ancora tiepido."},
        };
        break;
    case DLG_P_PROMISE:
        d.lines = {
            {"", "Posate i due lumini sul marmo. Sotto, l'Arno è pieno di fiammelle che vanno verso il mare."},
            {NINA, "Se metti il lumino e chiudi gli occhi puoi chiedere una cosa.", MOOD_SMILE},
            {ELIA, "Non è un compleanno."},
            {NINA, "Ho chiesto che la Torre non cada mai, che la mamma smetta di fare le notti in ospedale, e una cosa che riguarda te.", MOOD_SAD},
            {ELIA, "E cioè?", MOOD_SURPRISE},
            {NINA, "Che non mi lasci la mano. Stasera, ai fuochi. Promettilo.", MOOD_SAD},
        };
        d.options = {{"«Promesso. Non ti lascio.»", 1, true}, {"«Uffa. Va bene, promesso. Contenta?»", 2, true}};
        break;
    case DLG_P_PROMISE_YES:
        d.lines = {{NINA, "Promesso è promesso. Se no ti cade il naso.", MOOD_SMILE}, {ELIA, "Allora mi conviene.", MOOD_SMILE}};
        break;
    case DLG_P_PROMISE_SULK:
        d.lines = {{NINA, "Lo dici male ma vale lo stesso.", MOOD_SMILE}, {"", "Ti stringe due dita come fossero una maniglia."}};
        break;
    case DLG_P_FIREWORKS:
        d.lines = {
            {"", "Ore 21:15. Il primo fuoco si apre sopra il Ponte di Mezzo, così grande che la gente fa «ooh» tutta insieme."},
            {NINA, "Eli, non vedo! Sono tutti alti!", MOOD_SURPRISE},
            {ELIA, "Aspetta. Ora ti prendo in spalla.", MOOD_SMILE},
            {NINA, "Dopo. Prima guardiamo quello viola.", MOOD_SMILE},
            {"", "Il cielo diventa bianco. Alzi gli occhi."},
        };
        break;
    case DLG_M_SPIRES:
        d.lines = {
            {"", "L'acqua della Lavandaia ti si chiude sopra, e per un momento non è acqua: è un pomeriggio di maggio, davanti alla Spina."},
            {NINA, "Eli, sai quante punte ha questa chiesa?", MOOD_SMILE},
            {ELIA, "Si chiamano guglie."},
            {NINA, "Guglie. Le conto. Tu tieni il conto se mi distraggo. E dammi la mano, che cammino guardando in su.", MOOD_SMILE},
        };
        break;
    case DLG_M_SPIRES_NAME:
        d.lines = {{NINA, "Quella statua lì non ha un nome. Glielo diamo noi?", MOOD_SURPRISE}};
        d.options = {{"«Si chiama Ranieri, come il santo.»", 1, true}, {"«Signor Naso. Guarda che naso.»", 2, true}};
        break;
    case DLG_M_SPIRES_END:
        d.lines = {
            {NINA, "Ventinove. Ventinove e mezza, che quella è rotta.", MOOD_SMILE},
            {ELIA, "E adesso?"},
            {NINA, "Adesso la chiesa la tieni in tasca tutta intera. Così se un giorno sparisce la rimettiamo.", MOOD_SMILE},
            {"", "Torni nella notte ferma delle 21:17. In mano hai qualcosa di freddo e pesante: il Peso della Promessa."},
        };
        break;
    case DLG_M_MARKET:
        d.lines = {
            {"", "Il profumo del pane. Ma non è stanotte: è un sabato mattina, e le Vettovaglie sono piene di voci."},
            {NINA, "La mamma ha detto di prendere il pane. Ha detto anche: quello normale."},
            {ELIA, "E tu vuoi quello non normale.", MOOD_SMILE},
            {NINA, "Voglio il pane a forma di Torre.", MOOD_SMILE},
        };
        break;
    case DLG_M_MARKET_BREAD:
        d.lines = {{ADA, "Una torre di pane? Eccola qui. Pende, come quella vera. Due euro, e il resto in abbracci.", MOOD_SMILE}};
        d.options = {{"«Due euro e un abbraccio.»", 1, true}, {"«Nina, ne abbiamo solo uno e mezzo.»", 2, true}};
        break;
    case DLG_M_MARKET_END:
        d.lines = {
            {NINA, "La mangio un piano per volta. Il primo è tuo.", MOOD_SMILE},
            {ELIA, "Il primo è il più grosso.", MOOD_SMILE},
            {NINA, "Appunto.", MOOD_SMILE},
            {"", "Il pane ha ancora il calore del forno. Nella notte ferma, quel calore non ce l'ha più nessuno."},
        };
        break;
    case DLG_M_FALL:
        d.lines = {
            {"", "Ai piedi della Torre il Pendolo ti tira dentro. Stavolta non puoi guardare da un'altra parte."},
            {NINA, "Eli, tienimi. Sono tutti alti.", MOOD_PAIN},
            {ELIA, "Ti tengo. Stavolta ti tengo.", MOOD_PAIN},
            {"", "Tieni premuto. Non lasciarla."},
        };
        break;
    case DLG_M_FALL_HELD:
        d.lines = {
            {"", "Stringevi. Hai stretto con tutta la forza che avevi."},
            {"", "Poi il cielo si è aperto, tutta la gente ha alzato la testa, e l'hai alzata anche tu. La tua mano era sudata. La sua era piccola."},
            {ELIA, "Avevo quindici anni.", MOOD_SAD},
            {ELIA, "Avevo quindici anni, e ho guardato i fuochi.", MOOD_PAIN},
        };
        break;
    case DLG_M_FALL_LOOKED:
        d.lines = {
            {"", "Hai aperto la mano per indicare il fuoco viola. Era quello che voleva vedere lei."},
            {ELIA, "L'ho lasciata per farglielo vedere.", MOOD_SAD},
            {ELIA, "Volevo solo farle vedere il cielo.", MOOD_PAIN},
        };
        break;
    // ---------------- Ada e Tommaso
    case DLG_ADA:
        d.lines = {
            {ADA, "Scusi, signore col ferro addosso. Ha visto un bimbo? Dieci anni, maglia verde, le ginocchia sbucciate.", MOOD_SAD},
            {ADA, "Tommaso. È andato a vedere i fuochi dal Giardino Scotto, là in fondo al Lungarno. «Torno per il pane», ha detto.", MOOD_SAD},
            {ADA, "Il pane è nel forno da non so quanto. Non cuoce e non brucia. Come se aspettasse anche lui.", MOOD_SAD},
            {ELIA, "Vado a cercarlo."},
            {ADA, "Se me lo riporta, il forno è suo. E pure il batacchio della campana del mercato, che tengo sotto il banco."},
        };
        break;
    case DLG_ADA_WAIT:
        d.lines = {{ADA, "Al Giardino Scotto, di là dall'Arno, verso levante. Maglia verde. La prego.", MOOD_SAD}};
        break;
    case DLG_TOMMASO:
        d.lines = {
            {TOM, "Sto aspettando i fuochi. Sono fermi. Sono fermi da un sacco."},
            {ELIA, "La tua mamma ti cerca. Ada, il forno alle Vettovaglie."},
            {TOM, "Ada. È un bel nome. È di qualcuno che conosco?", MOOD_SMILE},
            {"", "Negli occhi ha già il grigio degli Scordati."},
            {TOM, "Se la vede, le dia questa. Non so perché. Mi sa che è sua.", MOOD_SAD},
            {"", "Ti mette in mano una barchetta di carta. Sopra, in stampatello: MAMMA."},
        };
        break;
    case DLG_ADA_CHOICE:
        d.lines = {{ADA, "È tornato da solo? Dov'è Tommaso? Perché ha quella faccia?", MOOD_SURPRISE}};
        d.options = {{"Dirle la verità: non si ricorda di lei  (+1 fiala)", 1, true}, {"Mentire: guarda i fuochi, torna presto  (+600 echi)", 2, true}};
        break;
    case DLG_ADA_TRUTH:
        d.lines = {
            {ELIA, "È al Giardino Scotto. Sta bene. Ma non si ricorda di lei. Mi ha dato questa.", MOOD_SAD},
            {ADA, "La barchetta. La facevamo la domenica.", MOOD_SAD},
            {ADA, "Allora ci vado io. Se lui non si ricorda, glielo ricordo io. Tutte le volte che serve.", MOOD_ANGRY},
            {ADA, "Tenga il batacchio. E questo filone, che per la prima volta stanotte è cotto.", MOOD_SMILE},
            {"", "Ottieni il Peso delle Voci e una fiala in più."},
        };
        break;
    case DLG_ADA_LIE:
        d.lines = {
            {ELIA, "Sta guardando i fuochi. Ha detto che torna presto.", MOOD_SAD},
            {ADA, "Ah. Meno male. Meno male, Signore.", MOOD_SMILE},
            {ADA, "Allora lo aspetto qui e tengo il pane in caldo. Prenda pure il batacchio: a me adesso non serve.", MOOD_SMILE},
            {"", "Ottieni il Peso delle Voci e 600 echi. Dietro di te, Ada si siede accanto al forno freddo."},
        };
        break;
    case DLG_ADA_AFTER:
        if (s.ada == AD_TRUTH)
            d.lines = {{ADA, "Ha detto «mamma» una volta. Una sola. Mi basta per tutta la notte.", MOOD_SMILE}};
        else
            d.lines = {{ADA, "Torna presto, vero? L'ha detto lui.", MOOD_SAD}};
        break;
    // ---------------- Bruno e i lumini di Rosa
    case DLG_BRUNO:
        d.lines = {
            {BRUNO, "Dé, bimbo, quell'armatura pesa più di te. Hai mica un cerino?", MOOD_SMILE},
            {BRUNO, "Ogni San Ranieri accendo i lumini per la mi' moglie, Rosa. Stasera li ho accesi tutti e si sono spenti tutti.", MOOD_SAD},
            {BRUNO, "Quattro erano, in giro per la città. Se non si riaccendono, lei mi va via. Già non mi ricordo di che colore aveva gli occhi.", MOOD_SAD},
            {"", "Rosa. La donna del banco, nel 2019. Quella che ti mise in mano il secondo lumino."},
            {ELIA, "Li riaccendo io.", MOOD_SMILE},
        };
        break;
    case DLG_BRUNO_WAIT:
        d.lines = {{BRUNO, "Ne mancano ancora. Piglia fiato, ma non troppo: io di tempo ne ho quanto ne vuoi, è la memoria che corre."}};
        break;
    case DLG_BRUNO_DONE:
        d.lines = {
            {BRUNO, "Verdi. Aveva gli occhi verdi.", MOOD_SMILE},
            {BRUNO, "Grazie, bimbo. E se quella bimba la ritrovi, tienila stretta.", MOOD_SAD},
            {"", "Il vecchio ti stringe la mano a lungo. La stanchezza ti scivola via (resistenza +2)."},
        };
        break;
    case DLG_BRUNO_AFTER:
        d.lines = {{BRUNO, "Guarda quanti lumini, sull'Arno. Il suo è quello storto.", MOOD_SMILE}};
        break;
    // ---------------- Marta
    case DLG_MARTA:
        d.lines = {
            {MARTA, "«Elia? Elia, mi senti? Scusa... stavo per dirti una cosa.»"},
            {MARTA, "«Ho perso il filo. Ho perso il nome. Il mio. Buffo, no? Una vita a firmare verbali.»"},
            {MARTA, "«Chi sono io, Elia? Se te lo ricordi ancora.»"},
        };
        d.options = {{"«Sei Marta Ghelardi. Hai inventato il Pendolo. Mi hai preso quando nessuno mi voleva.»", 1, true},
                     {"«Riposa, Marta. Il resto lo faccio io.»  (+1 Vigore)", 2, true}};
        break;
    case DLG_MARTA_KEEP:
        d.lines = {
            {MARTA, "«Marta. Sì. E tu sei quel tecnico impossibile che non compila mai il registro.»"},
            {MARTA, "«Allora resto. Parlami quando vuoi, anche se ti rispondo con la parola sbagliata.»"},
        };
        break;
    case DLG_MARTA_GO:
        d.lines = {
            {MARTA, "«Sì. Forse è meglio. Sono così stanca.»"},
            {MARTA, "«Bandini... no: Elia. Non è stata colpa tua. Questo me lo ricordo.»"},
            {"", "La radio fruscia, poi tace."},
        };
        break;
    case DLG_WEIGHTS:
        d.lines = {
            {"", "I tre pesi battono insieme, come un orologio che riparte."},
            {MARTA, "«Li hai tutti e tre? Promessa, ferro, voci. Adesso il Pendolo si può fermare abbastanza a lungo da parlargli.»"},
            {MARTA, "«Un problema solo: la via dei Miracoli passa dalla Torre della Muda, in Piazza dei Cavalieri. E lì c'è un guardiano molto affamato.»"},
            {ELIA, "Il conte Ugolino."},
            {MARTA, "«Lo conosci? Io l'ho dovuto cercare su un libro. Due volte.»"},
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
    if (e != END_CYCLE && e != END_NONE) {
        if (s.ada == AD_TRUTH) v.push_back("Alle Vettovaglie una fornaia e suo figlio impastano insieme. Lui la chiama per nome. Ogni tanto, «mamma».");
        else if (s.ada == AD_LIE) v.push_back("Alle Vettovaglie c'è un forno acceso e una sedia. Ada aspetta ancora.");
        if (s.bruno == BR_DONE) v.push_back("Bruno accende due lumini: uno per Rosa, uno per chi l'ha aiutato a ricordarla.");
        if (s.marta == MA_KEPT) v.push_back("Marta Ghelardi scrive tutto su un quaderno. Nella prima pagina c'è il tuo nome.");
        else if (s.marta == MA_LET_GO) v.push_back("La professoressa Ghelardi non ricorda quella notte. Tiene però una radio spenta sulla scrivania.");
    }
    return v;
}

const std::vector<IntroShot>& introShots() {
    static const std::vector<IntroShot> shots = {
        // Le prime due sono vedute della citta; quelle del laboratorio sono relative alla macchina (+x lungo l'Arno, +z verso il fiume).
        {{34, 17.0f, -6}, {-6, 12.0f, -8}, {-140, 6, -24}, {-190, 5, -26}, 6.0f, "", "Pisa, 16 giugno 2031. La sera della Luminara.", INTRO_CITY},
        {{-62, 5.0f, -30}, {-52, 8.0f, -26}, {0, 20, 0}, {0, 28, 0}, 5.5f, "", "Sotto la città, la squadra della professoressa Ghelardi accende per la prima volta il Pendolo Isocrono.", INTRO_TOWER},
        {{10, 4.5f, 9}, {6, 3.2f, 5}, {0, 2.2f, 0}, {0, 2.2f, 0}, 5.5f, "Ghelardi", "«Prova numero uno. Si torna indietro di sessanta secondi. Niente di più.»", INTRO_LAB},
        {{4, 2.4f, -5}, {3, 2.2f, -3.5f}, {0, 2.0f, 0}, {0, 2.3f, 0}, 4.5f, "Ghelardi", "«Elia, destinazione confermata?»", INTRO_LAB},
        {{3.1f, 2.05f, -1.5f}, {2.7f, 2.0f, -1.3f}, {0, 2.1f, 0}, {0, 2.2f, 0}, 3.0f, "Elia", "«...Confermata.»", INTRO_LAB},
        {{8, 3.5f, 5}, {13, 6.0f, 8}, {0, 2.5f, 0}, {0, 3.0f, 0}, 3.6f, "", "21:17", INTRO_LAB},
        {{3.8f, 1.1f, 2.2f}, {4.4f, 2.0f, 1.2f}, {0, 0.4f, 0}, {0.6f, 1.0f, -0.2f}, 5.0f, "", "Quando riapri gli occhi, tutti gli orologi della città segnano ancora le 21:17.", INTRO_ELIA},
    };
    return shots;
}
