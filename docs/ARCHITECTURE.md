# Altrove: architettura del porting in Flutter per Android

> **Stato:** approvato l'8 dicembre 2026, comprese tutte le proposte del §16. Fase 2 in corso.
> **Fonte di verità:** [`reference/altrove-riferimento.html`](../reference/altrove-riferimento.html). I numeri di riga citati qui (`L123`) si riferiscono a quel file.
> **Lingue:** questo documento è in italiano. Codice e commenti saranno in inglese, i testi dell'interfaccia in italiano (con l'inglese come seconda lingua).

---

## 0. Le scelte principali

1. **Tutto ciò che suona sta in C++.** Una libreria nativa (`libaltrove`) contiene: un motore che riproduce le semantiche della Web Audio API; il port 1:1 di `tick()`, `loTick()`, dei sette compositori, delle carte, della discesa, delle sessioni e di `apply()`; gli strumenti a modelli fisici. Dart, quando chiama, imposta i parametri e legge lo stato. Il suono non dipende mai da un timer di Dart.
2. **La logica generativa gira sul thread audio**, scandita dal tempo audio stesso: un passo di controllo ogni 0,1 s di tempo audio, come il `setInterval(tick,100)` del web (L876). Quindi non può né arrivare in ritardo né essere rallentato a schermo spento, e il risultato è deterministico.
3. **Uscita audio con Oboe** (AAudio, con OpenSL ES come ripiego) invece di miniaudio. Il motivo è al §4.4. Miniaudio resta un'opzione solo per una build Windows di sviluppo, che non verrà rilasciata.
4. **La fedeltà è un contratto verificabile, a tre livelli** (§1): bit per bit sui semi; identica sugli eventi a parità di "dadi"; equivalente per specifica sul DSP, misurata contro render di Chrome del file di riferimento.
5. **Un banco di prova in Node.js esegue il riferimento così com'è.** Lo script viene estratto dall'HTML, la Web Audio viene simulata e `Math.random` viene sostituito da un flusso con seme. Il banco produce i valori attesi (golden) per hash, rng, sogni e tracce complete del compositore. Le tabelle (`ENV`, `SEC`, `TR`, `DP`, progressioni, palette) e i testi italiani vengono **generati dal riferimento** e non ricopiati a mano.
6. **Le scene sono un port 1:1 su `CustomPainter`.** Una funzione `draw*` diventa un painter, con gli stessi nomi e lo stesso ordine delle operazioni. Leggono lo snapshot nativo e una coda di eventi con timestamp in tempo audio, come oggi `lo.vq`.
7. **Lo stato `S` resta lo stesso JSON** (chiave `tdn-v2`) in `shared_preferences`. Le preferenze nuove, solo mobile (parallasse, schermo acceso), vanno sotto una chiave separata, così `S` non cambia.

---

## 1. Che cosa significa "fedele": il contratto

Il riferimento chiama `Math.random()` in **155 punti**: probabilità dei colpi, umanizzazione, fill, mutazioni dei motivi, scelta delle carte, rumore. Quindi il web stesso non è riproducibile, se non nelle parti con seme. Per questo la fedeltà si definisce su tre livelli, e ciascuno ha i suoi test.

| Livello | Che cosa | Garanzia | Come si verifica |
|---|---|---|---|
| **A. Bit per bit** | `hash`, `rng`, e tutto ciò che deriva dal seme: modo/tonalità, `V` (periodi, fasi, note, pan, campane), pietre del giardino, `buildEsc`, `buildRings`, `buildLofi` (progressioni, motivi, `dB`, `hrB`, `srng`), `deg/oct` di Solaris, particelle delle scene (`rng(7)`, `rng(31)`) | Valori identici in Dart e C++ rispetto al JS | Golden JSON prodotti da Node a partire dal codice estratto dal riferimento |
| **B. Identico a parità di dadi** | Tutte le decisioni compositive: sezioni, accordi, voicing, colpi, note, durate, velocity, istanti | Con lo stesso flusso di dadi, la traccia degli eventi nativa coincide con quella del JS (tempi e valori entro 1e-9) | Banco di prova (§12): `Math.random` del riferimento sostituito dallo stesso mulberry32 usato in C++ |
| **C. Equivalente per specifica** | DSP: oscillatori, filtri, inviluppi, riverbero, compressore | Stesse formule della specifica Web Audio e degli **stessi dettagli di Chromium che cambiano livello e timbro** (§4.2). Il bit per bit non è possibile e non è l'obiettivo | Render offline confrontati con render di Chrome (`OfflineAudioContext`) del riferimento stesso: RMS e picco per secondo, centroide spettrale, differenza Scrivania→Marea |

Il livello B è più forte della richiesta "sequenza delle sezioni uguale al web": a parità di dadi coincide ogni singola nota. La sequenza delle sezioni dipende solo dal seme (`lo.srng`, L637/L644-646) **e dalla traiettoria della profondità**, perché `deep` filtra le transizioni (L642-645). A parità di seme e di traiettoria è identica anche con dadi diversi.

**Cosa cambia volutamente** (e solo questo): la disposizione dell'interfaccia; la risoluzione delle scene (piena densità del dispositivo, mentre il web si ferma a DPR 2, L942); la dissolvenza incrociata tra scene al posto della dissolvenza dal nero (L1205); la parallasse; l'oscurità extra in modalità notte. Il web in una scheda nascosta ha i timer rallentati e la discesa lo-fi salterebbe: qui no, ed è un miglioramento implicito.

---

## 2. Inventario del riferimento

| Righe | Contenuto |
|---|---|
| L12-176 | CSS e markup del pannello: sezioni Seme, Asse, Discesa, Atmosfera, Nastro, Sessione, Deriva, Luoghi/Stazioni, Zen |
| L181-233 | `IN_IV`, `RED_IV`, `BLUE_IV`, **`ENV`**: 7 ambienti con `name/sub/axisH/ends/tap/aria/sl/pre/cards/modes/base` |
| L235-236 | `LQ` (qualità degli accordi lo-fi), `STN`, `stn()` (soglie .14/.38/.62/.86) |
| L237-253 | **`S`** (default), `take`, caricamento `tdn-v2`/`tdn-v1`, `save` (debounce 400 ms), `getV/setV/nm` |
| L255-260 | **`hash`**, **`rng`** (mulberry32), `mtof`, `clamp`, `sm`, `speed` |
| L262-269 | Stato di runtime: `V`, `waves`, `mimoids`, `rings`, `esc`, `lo`, `glides`… |
| L271-285 | `pickNote`, **`dream()`**: sogno dal seme, con offset +23/+41/+53/+11/+7 per ambiente |
| L288-293 | `curve` (saturazione tanh), `impulse` (IR generata) |
| L294-360 | **`initAudio`**: tutto il grafo statico (bus, eco, nastro, riverbero, compressore, atmosfere, bordone, mandala, catena lo-fi) |
| L361-396 | `retune`, `regen`, `syncUI`, **`apply()`**: da parametri a target dei nodi |
| L397-463 | Voci di Terminal (`softVoice`, `playTerm`, `bell`, `drop`) e Mare (`playSea`, `seaWave`, `lap`) |
| L466-485 | Escher: modi, `buildEsc`, `metaStep`, `escNote`, `shepNote` (scala di Shepard) |
| L488-515 | Giardino: `gardenPad`, `kotoNote/kotoPhrase`, `shishi`, `drip`, `rake`, `rustle` |
| L518-539 | Mandala: `TIERS`, `buildRings`, `kOf/isHit` (euclideo), `harmFreq`, `mallet`, `whoosh`, `deposit` |
| L542-586 | Solaris: `solNote`, `boom`, `playSol`, `respond`, `deformWord`, `guestPlan/guestVoice`, `symPlan/symPlay` |
| L589-653 | Lo-fi, armonia e forma: `tonicBass`, `chRoot`, `chNotes`, `melMidi`, `snap`, **`SEC`, `TR`, `DP`, `COMP`, `PMAJ`, `PMIN`**, `hatV`, `genMotif`, `answer`, **`buildLofi`**, `loMutate`, **`nextSection`** |
| L657-712 | Lo-fi, banco strumenti: `lp1/hp1/norm/tailFade`, **`rRhodes`**, `rPluck` (KS frazionario), `rBass`, `rGuitar`, `rKick`, `rSnare`, `rRim`, `rBrush`, `rHat`, `buildBank` |
| L713-734 | Lo-fi, esecutori: `pick`, `pb`, `rh`, `loBass`, `loLead`, `loKick`, `loSnare`, `loHat`, **`voiceLead`**, `pop` |
| L735-818 | Lo-fi, motore: **`loStep`**, **`loMel`**, **`loTick`** |
| L821-876 | Tempo: `fmt`, `arcVal`, **`tick()`** |
| L878-937 | `glide`, `card`, `showCard`, `toast`, `toggle`, `renderEnv`, `switchEnv`, gestori dei controlli, `poke` |
| L940-957 | Infrastruttura canvas, `overlays` (nebbia, usura del nastro, vignetta) |
| L958-1201 | Scene: `drawTerminal`, `drawSea`, `drawSol`, `drawEscher`, `drawGarden`, `drawMandala`, `drawLofi` |
| L1202-1221 | Ciclo `draw`, hit-test al `pointerdown`, avvio |

Conteggi utili per dimensionare il lavoro: 44 punti di creazione di oscillatori, 51 di filtri biquad, 14 di buffer source, 9 di stereo panner e 7 chiamate a `sort` (una con comparatore casuale, L519).

---

## 3. Architettura generale

```
┌───────────────────────── Flutter / Dart (isolate principale) ─────────────────────────┐
│  UI: scena a tutto schermo · mini-barra · bottom sheet · binario Profondità · puntini │
│  Scene: CustomPainter + Ticker  ◄── snapshot + eventi (tempo audio → tempo del frame) │
│  Modello S (JSON tdn-v2) · shared_preferences · ARB it/en                             │
│  Piattaforma: audio_service (servizio + notifica) · audio_session (focus) · sensori   │
└──────────▲ lettura lock-free (seqlock + ring)            │ comandi (coda SPSC) ───────┘
           │                    dart:ffi  (API C)          ▼
┌──────────────────────────────── libaltrove (C++20) ───────────────────────────────────┐
│  THREAD AUDIO (callback Oboe), a quanti di 128 campioni:                              │
│    1. legge i comandi → World                                                         │
│    2. a ogni confine di 0,1 s di tempo audio: World::tick(0.1)                        │
│         = tick() + loTick() + carte + glide + discesa + sessione + apply()           │
│         → i compositori istanziano voci (pool) con automazioni datate al campione     │
│    3. render: voci → bus → grafo statico → compressore → (anatra) → uscita            │
│    4. pubblica snapshot (seqlock) ed eventi (ring con sovrascrittura)                 │
│  THREAD WORKER: IR del riverbero + partizioni FFT, banco strumenti (+cache su disco),  │
│                 coda lunga della convoluzione                                         │
└───────────────────────────────────────────────────────────────────────────────────────┘
Android (Kotlin): MainActivity (AudioServiceActivity) · canale "altrove/system" per le
zone di esclusione dei gesti e il wake lock parziale · manifest con FGS mediaPlayback
```

### 3.1 Modello di tempo e thread

- **Tempo audio** = campioni renderizzati / sr, a quanti di 128 campioni. Equivale a `AudioContext.currentTime`.
- **Tick**: `World::tick(dt = 0.1)` gira al primo confine di quanto ≥ k·0,1 s. Nel web `dt` è tempo reale con jitter; qui vale esattamente 0,1. Teniamo proprio 0,1 perché molte probabilità sono scritte come `Math.random() < rate·dt` (L842-844, L867-868): cambiare il passo cambierebbe le densità.
- **Lookahead**: restano i 0,3 s di `loTick` (L813) e i 0,25 s di mandala ed escher (L834, L849). Non serve mai il "reset per ritardo" di L812, perché il tick non arriva mai in ritardo. Lo lasciamo solo per l'avvio.
- **Callback grandi**: un callback Oboe in modalità risparmio può durare decine di ms. Il motore renderizza più quanti per callback e intercala i tick al quanto giusto, quindi la precisione temporale non dipende dalla dimensione del buffer.
- **Regole real-time** sul thread audio: niente allocazioni, lock o syscall. Pool preallocati per voci, nodi ed eventi. Flush-to-zero dei denormali impostato all'ingresso del callback.
- **Lavori pesanti sul worker**: `impulse()` più la preparazione delle partizioni FFT, il banco strumenti e la coda lunga della convoluzione. Il risultato passa al thread audio con uno scambio atomico di puntatori; la memoria viene liberata sul worker.
- **Pausa**, come sul web (L893-896): `arc` scende con costante 0,5 s e il mondo continua a fare tick (sul web le scene si muovono anche in pausa). Quando `arc` è a 0 e stabile, il render si mette in bypass (scrive zeri ma fa avanzare il tempo), così la CPU scende quasi a zero. Se l'app non è visibile ed è in pausa da più di 10 s, lo stream Oboe viene chiuso e il servizio esce dal foreground. Si riapre quando si preme play o l'app torna visibile.

---

## 4. Motore audio nativo: i mattoni Web Audio

### 4.1 Struttura

- **`wa::Context`**: frequenza di campionamento, `currentTime`, quanto di 128 campioni, pool.
- **`wa::AudioParam`**: timeline di eventi secondo la specifica Web Audio (§ "Computation of Value"): `setValueAtTime`, `linearRampToValueAtTime`, `exponentialRampToValueAtTime`, `setTargetAtTime`, `cancelScheduledValues`, più il valore intrinseco (`.value = …` alla creazione) e la **somma degli ingressi audio collegati al parametro**. Il riferimento collega LFO a `gain`, `frequency`, `detune`, `delayTime`, alla `frequency` dei filtri e al `detune` delle buffer source. Distinzione a-rate/k-rate come da specifica (`playbackRate` e `detune` delle buffer source e i parametri del compressore sono k-rate). La lettura di `value` restituisce l'ultimo valore calcolato, come serve a L375.
- **Grafo statico**: port riga per riga di `initAudio` (L294-360), ordinato topologicamente. Il ciclo dell'eco (L306) si chiude attraverso il delay, come impone la specifica (ritardo minimo di un quanto, qui irrilevante perché 1,37 s ≫ 128 campioni).
- **Voci transitorie**: ogni funzione del JS che crea nodi (`playTerm`, `solNote`, `pb`, …) diventa una `Voice`, cioè un sottografo preso da un pool. L'API di costruzione ricalca il JS, così il port si legge accanto all'originale:
  ```cpp
  auto& lp = v.biquad(Lowpass, fr * 6); lp.frequency.setTargetAtTime(fr * 1.5, t, 1.5);
  auto& e  = v.gain(0); e.gain.setValueAtTime(0, t); e.gain.linearRampToValueAtTime(.16 * am, t + .06);
  ```
  Una voce si libera quando tutte le sue sorgenti sono ferme (`stop` passato) e la coda è sotto −120 dBFS. Il pool ha un budget: 384 voci e 4096 nodi, da confermare con la profilazione. Se si esaurisce, si ruba la voce più vecchia e più bassa con una rampa di 5 ms; le diagnostiche contano ogni furto.
- **Regole sui canali**: up-mix e down-mix "speakers" della specifica (mono→stereo copiato su L e R). Il dettaglio conta: il rumore è un buffer **stereo** (L310), quindi le sorgenti di rumore sono stereo e lo `StereoPanner` usa la formula stereo; gli oscillatori sono mono e usano quella mono.

### 4.2 Nodi e dettagli da replicare

| Nodo | Uso nel riferimento | Dettagli che cambiano il suono |
|---|---|---|
| `OscillatorNode` (sine, triangle, sawtooth) | bordone, voci, LFO, FM della campana (L417) | Tabelle a banda limitata e **normalizzate come `PeriodicWave` di Chromium**: range per frazioni d'ottava, interpolazione tra tabelle. Ne dipendono ampiezza e brillantezza di dente di sega e triangolo. `frequency` e `detune` a-rate (detune in cent). Start e stop precisi al campione |
| `BiquadFilterNode` | lowpass, highpass, bandpass, lowshelf | Formule della specifica: per **lowpass/highpass la Q è in dB**, per bandpass è lineare, lowshelf con S=1 e `gain` in dB. Q di default 1. Frequenza limitata a [0, Nyquist]. Coefficienti per campione quando il parametro è automatizzato o modulato (come Chromium), per blocco quando è costante. Stereo per canale |
| `GainNode` | ovunque | a-rate. Inverter a −1 (L353) |
| `StereoPannerNode` | posizione delle voci, tremolo del Rhodes | Equal-power, formule distinte per ingresso mono e stereo |
| `WaveShaperNode` | nastro (`curve(k)`, 1024 punti), **bitcrusher** (65536 punti a gradini da 2⁹, L350) | Mappatura `(len-1)/2·(x+1)` con interpolazione lineare e clamp agli estremi, `oversample='none'` |
| `DelayNode` | eco 1,37 s in retroazione; nastro 30 ms modulato da wow (0,37 Hz) e flutter (5,3 Hz) | `delayTime` a-rate con interpolazione lineare (come Chromium) |
| `ConvolverNode` | riverbero con IR di 3+9·umid s (`impulse`, L289) | **`normalize=true` con la scala di normalizzazione di Chromium** (costanti da riportare dal sorgente al momento del port): l'IR del JS è già normalizzata, ma il browser applica la sua scala in più, che dipende dalla lunghezza. IR stereo con ingresso stereo, canale per canale. Partizionata non uniforme: testa uniforme a 128 campioni sul thread audio, coda a blocchi grandi sul worker (FFT pffft con NEON e convolutore stile FFTConvolver). Cambio IR come `regen` (L362): wet a 0 (τ 0,08), scambio dopo ≥380 ms, poi risalita (τ 0,6) |
| `DynamicsCompressorNode` | master (−20 dB, 3:1, 50 ms / 800 ms) | **Port del `DynamicsCompressorKernel` di Chromium** (licenza BSD): knee di default 30 dB, pre-delay di circa 6 ms, rilascio adattivo e **guadagno di compensazione automatico**. Determina il livello finale, quindi è indispensabile per il test dei 7 dB |
| `AudioBufferSourceNode` | rumore in loop, banco lo-fi | `loop`, offset di `start`, `playbackRate`·2^(detune/1200) k-rate, buffer a 32 kHz e 16 kHz riprodotti alla frequenza del dispositivo con **interpolazione lineare** come Chromium (contribuisce al carattere lo-fi), `stop` |
| `AudioBuffer` | rumore 4 s stereo, IR, banco | float32 |

**Dettagli scoperti nella fase 2, verificati contro Chrome 158** (`test_chrome_golden.cpp`: 13 grafi, SNR tra 78 e 125 dB):

- **Retroazione con un quanto in più.** Chromium elabora il grafo "a richiesta" partendo dall'uscita: un nodo richiesto due volte nello stesso quanto restituisce l'uscita del quanto precedente. Quindi in un anello con un delay (l'eco di L306) ogni giro dura delayTime + 128 campioni. Il motore lo riproduce: gli archi che rientrano in un delay da un nodo elaborato dopo di lui sono marcati come "tardivi" e vengono scritti al quanto successivo.
- **Biquad con automazione.** I coefficienti esatti sono calcolati ogni 32 campioni e interpolati linearmente in mezzo. Lo scarto da Chrome resta sotto 1e-4 nei casi di prova, e il costo cala di molto.
- **FFT.** Per ora è una radix-2 scritta da noi, sia per le tabelle d'onda sia per il convolutore. Si passa a pffft solo se le misure sul telefono lo chiedono.

**Igiene numerica.** Asserzioni contro NaN/Inf su ogni bus nelle build di debug e nei test. Nessun limitatore aggiunto, perché il web non ne ha. C'è solo un clamp di sicurezza a ±1 in uscita, contato dalle diagnostiche, che i test pretendono non scatti mai.

**Ottimizzazione prevista, solo se la profilazione la richiede.** I sottografi statici di ogni ambiente stanno dietro il loro gate (`envT`, `envM`, `envS`, `envD`, `envE`, `envG`, `envL`). Quando un gate ha target 0 ed è sotto 1e-5, il suo sottografo esclusivo può essere saltato; la fase degli LFO viene ricalcolata analiticamente al risveglio. La rientrata passa sempre dalla rampa del gate (τ 1,4 s), quindi non si sente. Va verificato con un confronto A/B offline.

**Canali (emerso nella fase 4).** In Chromium il numero di canali di un ingresso è il massimo fra le connessioni *attive*, anche silenziose. Le regole:
- una sorgente stereo conta 2 canali anche prima di partire;
- una sorgente finita disattiva le sue uscite dal quanto successivo;
- un nodo senza coda con un solo ingresso disattivato si disattiva a sua volta;
- i biquad si reinizializzano quando il conteggio cambia;
- il panner sceglie la legge mono o stereo da quel conteggio.

Esempio: il clic di rumore della `kotoNote`. Senza queste regole il panning dei parziali dopo il clic era sbagliato, con 22 dB di SNR contro 131. Lo stesso valeva per gli hi-hat del lo-fi, che salgono da 55 a 93 dB.

### 4.3 Il banco strumenti lo-fi

- Port esatto di `rRhodes` (5 modi con frequenza 6,27 e 17,55, pickup asimmetrico `tanh` razionale, tonfo del martelletto), `rPluck` (Karplus-Strong a ritardo frazionario, eccitazione con posizione del pizzico), `rBass`, `rGuitar`, `rKick`, `rSnare`, `rRim`, `rBrush`, `rHat`. Stesse frequenze di campionamento del JS (32 kHz, il basso a 16 kHz) e stessa griglia di note: basso 28-55 a passi di 3, Rhodes 45-84 a passi di 3 in due strati (vel .38 e .85), chitarra 52-88 a passi di 3, tre hi-hat diversi.
- Il rumore interno usa un **flusso dedicato con seme fisso**, quindi il banco è deterministico.
- **Cache su disco**: `getApplicationSupportDirectory()/bank-v<GEN>-<hash>.bin` (PCM float32 più intestazione e checksum). Il calcolo parte sul worker all'avvio dell'app. Se il banco non è pronto quando parte il suono, vale la semantica del web: gli strumenti mancanti tacciono (`if(!R)return`) e il lookahead passa a 0,75 s (L813). Il ricalcolo in C++ è stimato sotto 1 s su un telefono di fascia media; la memoria circa 30 MB in float32.

### 4.4 Uscita audio: Oboe

| | Oboe | miniaudio |
|---|---|---|
| Android (AAudio, ripiego OpenSL ES) | sì, è la libreria raccomandata da Google | sì |
| `PerformanceMode::PowerSaving` (buffer grandi, meno risvegli: ideale per ore a schermo spento) | sì | parziale |
| `Usage::Media` + `ContentType::Music` (contano per focus e routing) | sì | limitato |
| Timestamp di presentazione (per sincronizzare le scene con ciò che si **sente**) | `getTimestamp(CLOCK_MONOTONIC)` | no |
| Riapertura dopo una disconnessione (cuffie, Bluetooth) e conteggio degli xrun | sì | in parte |

Scelgo **Oboe**. Miniaudio porterebbe anche un grafo di nodi che però non ha le semantiche Web Audio, quindi il motore DSP va scritto comunque. L'interfaccia `AudioOutput` è astratta: `OboeOutput` per Android, `OfflineOutput` per test e render. Volendo, `MiniaudioOutput` (WASAPI) serve per far girare l'app su Windows durante lo sviluppo, utile ora che non c'è un telefono collegato.

Configurazione dello stream: float, stereo, frequenza nativa del dispositivo (di solito 48 kHz), `PowerSaving`, `SharingMode::Shared`. Ripiego su `PerformanceMode::None` se i test sul dispositivo mostrano problemi.

---

## 5. World: la logica generativa in C++

### 5.1 Stato

- **`State`**: lo stesso `S` del web (L237-244), con il JSON in ingresso e uscita.
- **`Runtime`**: le variabili di L262-268 (`V`, `waves`, `attn`, `sunPhase`, `rings`, `esc`, `lo`, `glides`, `elapsed`, `played`, `nextCard`, …), in strutture a capacità fissa.
- **Tabelle** (`ENV` numerico, `LQ`, `SEC`, `TR`, `DP`, `COMP`, `PMAJ`, `PMIN`, `TIERS`, `LOWER`): generate dal riferimento (§11.3).

### 5.2 Mappa delle funzioni

| JS (righe) | Modulo C++ | Note |
|---|---|---|
| `hash`, `rng`, `mtof`, `clamp`, `sm`, `speed` (L255-260) | `core/rng.*`, `core/js_math.h` | uint32; la divisione per 2³² resta in double |
| `pickNote`, `dream` (L271-285) | `world/dream.cpp` | Ricevono da Dart il seme già normalizzato (§7) |
| `curve`, `impulse` (L288-293) | `world/tape.cpp`, `world/reverb_ir.cpp` | `impulse` gira sul worker con il flusso di rumore |
| `initAudio` (L294-360) | `world/graph_build.cpp` | Stesso ordine di costruzione e di consumo dei numeri casuali |
| `retune`, `regen`, `apply` (L361-396) | `world/apply.cpp` | `apply()` gira sul thread audio, su comando o con `applyAcc ≥ .5` |
| Terminal (L397-419, `drop` L441) | `envs/terminal.cpp` | `softVoice`, `playTerm`, `bell`, `drop` |
| Mare (L420-463) | `envs/mare.cpp` | `playSea`, `seaWave`, `lap` |
| Escher (L466-485) | `envs/escher.cpp` | `modeStep`, `buildEsc`, `metaStep`, `escNote`, `shepNote` |
| Giardino (L488-515) | `envs/giardino.cpp` | |
| Mandala (L518-539) | `envs/mandala.cpp` | `deposit` resta in Dart: è solo visivo |
| Solaris (L542-586) | `envs/solaris.cpp` | `deformWord` lavora su code point (§7) |
| Armonia lo-fi (L589-595, L729-731) | `envs/lofi/harmony.cpp` | `voiceLead` |
| Forma lo-fi (L597-653) | `envs/lofi/form.cpp` | `genMotif`, `answer`, `buildLofi`, `nextSection`, `loMutate` |
| Banco (L657-712) | `envs/lofi/bank.cpp`, `bank_cache.cpp` | §4.3 |
| Esecutori (L713-734) | `envs/lofi/players.cpp` | `pick`, `pb`, `rh`, `loBass`, `loLead`, `loKick`, `loSnare`, `loHat`, `pop` |
| `loStep`, `loMel`, `loTick` (L735-818) | `envs/lofi/composer.cpp` | |
| `arcVal`, `tick` (L823-875) | `world/world.cpp` | Stesso ordine degli ambienti dentro `tick` |
| `glide`, `card` (L878-885) | `world/cards.cpp` | Il testo non viene prodotto qui: si emette un evento (§8) |
| `toggle`, `switchEnv`, `poke`, ascoltatori (L891-937) | `world/commands.cpp` | Comandi provenienti da Dart |

### 5.3 Accoppiamenti tra disegno e suono

Tre punti in cui il web lega la logica al ciclo di disegno vanno risolti in modo esplicito:

1. **Soffio del mandala**: il reset di `growT` a 5 s dal soffio avviene dentro `drawMandala` (L1131), e `growT` decide quali anelli suonano. Qui il reset passa nel tick nativo, a `blowStart + 5 s`, ed emette un evento; Dart svuota i granelli nello stesso istante.
2. **`esc.w`, `shepNext`, foglie, `dripV`, mimoidi** usano `performance.now()` dentro `tick`: qui si usa il tempo audio, con effetto equivalente.
3. **`clk()`** (L523) usa il tempo audio quando si suona e `performance.now()` in pausa: qui il tempo del motore avanza anche in pausa (§3.1), quindi è uno solo.

### 5.4 Lo-fi: dove stanno nel codice gli invarianti richiesti

| Invariante | Dove nel riferimento | Nota per il port |
|---|---|---|
| Un solo orologio, tutto sulla battuta, niente poliritmia | `loStep` a sedicesimi, `lo.next += sd` (L736, L788) | `sd = 60/(76−28d)/4` in double, come in JS |
| BPM = 76 − 28·profondità; a 0,98 ≈ 48,6 BPM, due battute ≈ 10 s | L736, L808 | |
| Discesa 20/45/90 min o ferma; riparte da dove l'utente lascia il cursore; pausa al tocco; la Marea resta per sempre | `loTick` L806 (`p.axis += dt/(S.desc·60)`, si ferma a .98, in pausa con `lo.hold` o durante un glide dell'asse); L932, L1212; `arcVal` senza sessione in lo-fi (L823, L871) | Gira nel tick nativo, quindi avanza a schermo spento |
| Hi-hat → crepitio → pioggia | `hatL` (L763), `boost`/`rate` dei pop (L815-816), `rE` pioggia (L817), `lRainG` (L391) | |
| Rullante → rim → spazzola → silenzio | `wS/wR/wB` (L725-726), `snL` (L763) | |
| Cassa → solo l'uno → sub che respira ogni 2 battute con il bus musicale | `kx`, `k1` (L763, L766-767, L775); respiro su `lMus`, `lSubG`, `lBreathN/F` (L754-759) | `lo.bT0/bDur/bA` nello snapshot (fase del respiro) |
| Groove fantasma sugli accordi | `gg` (L773-774) | |
| Melodia ×1/×2/×4, meno note, aggancio all'accordo, registro più basso | `aug` (L792), `keep` (L798), `snap` sopra .4, −12 sopra .5, tetto `84−12d` (L799) | |
| Armonia completa → due accordi → uno; ritmo armonico più lento | `kind`, `hr` (L742-748), `lo.simple` (L633-634) | |
| "Nessuno spavento" | attacchi e spread che crescono con d (L750-753, L800), `melL` (L797) | Vengono gratis con un port fedele |
| Oltre Lampada niente pause, stop, fill né intro | `deep = d ≥ .35` (L642-645), fill solo con `d < .35` (L741), filtro intro e pausa (L651-652) | Una sezione già cominciata prima di .35 finisce comunque: è la semantica del web (vedi §16, domanda 6) |
| Forma a sezioni, catena `TR`, domanda e risposta, fill e stop | `SEC`, `TR`, `DP`, `COMP` (L597-612), `genMotif`/`answer` (L618-626) | |
| Tremolo stereo del Rhodes, voice leading, bitcrusher della batteria | L351-353, L729-731, L350 | |
| Circa −7 dB di picco dalla Scrivania alla Marea | `lLvl = .64−.04d`, `lLp`, `lRevG` (L390) più tutto ciò che sopra | Verificato contro il render di Chrome (§12) |

---

## 6. Determinismo: regole di porting obbligatorie

1. **Due flussi casuali** in C++, entrambi mulberry32:
   - `dice` sostituisce ogni `Math.random()` della logica e degli esecutori, nello stesso ordine di consumo del JS. In produzione ha un seme preso dall'orologio; nei test, un seme fisso.
   - `noise` serve per il buffer di rumore, `impulse` e il banco.
   Il banco di prova applica la stessa separazione al JS con una patch testuale documentata.
2. **Ordine di valutazione.** JS valuta gli argomenti e le dichiarazioni `const a=…,b=…` da sinistra a destra; C++ non garantisce l'ordine degli argomenti. Regola: **mai più di una chiamata a `dice` nella stessa espressione**, si usano variabili locali in sequenza. Un controllo statico nei test (grep su pattern) e la revisione del codice la fanno rispettare. I test di traccia (§12) intercettano ogni violazione.
3. **Aritmetica JS.** `Math.round(x)` diventa `floor(x+0.5)`, non `std::round`. `%` su double diventa `fmod` in C++ e `remainder()` in Dart (il `%` di Dart è euclideo e sbaglia sui negativi). `Math.imul`, `>>>0` e `|0` si traducono in operazioni su uint32/int32. Tutta la logica compositiva in double.
4. **Ordinamenti.** `hs.slice().sort(()=>r()-.5)` (L519) usa un comparatore casuale: il risultato dipende dall'algoritmo di V8 (TimSort: `CountAndMakeRun` più `BinaryInsertionSort` per array corti) e dall'ordine esatto delle chiamate al comparatore. Va replicato in `core/v8_sort.h`. Tutti gli altri `sort` diventano `std::stable_sort` con lo stesso comparatore: V8 è stabile, e a L621 ci sono pareggi reali.
5. **Testo del seme.** `hash` lavora su **unità UTF-16** (`charCodeAt`). Dart normalizza con `trim()` e `toLowerCase()` con semantica JS e passa a C++ le unità UTF-16. Per Solaris passa anche i code point e i flag `\p{L}` (`RegExp(r'\p{L}', unicode: true)`), che servono a `guestPlan` e `deformWord`. I test includono accenti, maiuscole accentate, emoji (coppie surrogate) e stringa vuota.
6. **Valori di default e falsy**: `P.seed||'sogno'`, `S.session||60` e simili vanno portati alla lettera.

---

## 7. Ponte Dart ↔ nativo

### 7.1 API C (`src/bridge/altrove_engine.h`; binding Dart scritti a mano in `lib/src/bindings.dart`, perché `ffigen` richiede libclang)

```c
int  alt_init(const AltConfig* cfg);            // directory di cache, sr preferita, flag di diagnostica
void alt_shutdown(void);
int  alt_output_start(void);  void alt_output_stop(void);

void alt_load_state_json(const char* utf8);     // S completo, già fuso da Dart con take()
int  alt_dump_state_json(char* buf, int cap);   // per il salvataggio (thread non RT)

void alt_command(const AltCommand* c);          // in coda SPSC verso il thread audio
void alt_snapshot(AltSnapshot* out);            // copia coerente (seqlock)
int  alt_events(AltEvent* out, int cap, uint64_t* cursor);  // eventi dopo il cursore
void alt_preview(int env, AltSnapshot* out);    // sogno di un altro ambiente, per lo swipe (puro)
void alt_diagnostics(AltDiag* out);             // xrun, tempi di callback, furti di voci, clamp
```

### 7.2 Comandi (Dart → nativo)

`SetParam(env, key, value)` (chiavi enumerate dalle tabelle generate), `SetAge`, `SetVolume`, `SetAging`, `SetDrift`, `SetSession`, `SetDesc`, `SetCycle`, `SetSeed(env, utf16, codepoints, letterFlags)`, `SwitchEnv`, `Play`, `Pause`, `ApplyPreset(i)`, `MuteVoice(i)`, `MuteRing(i)`, `EscherFlip`, `LofiHoldToggle`, `Blow`, `Poke`, `Duck(gain)`.

L'hit-test della scena resta in Dart, perché usa la geometria del disegno (L1208-1219); al nativo arriva solo l'azione risultante.

### 7.3 Snapshot (nativo → Dart, letto a ogni frame)

Tempo del motore e `CLOCK_MONOTONIC` corrispondente, latenza d'uscita (da Oboe), `running`, `ended`, `elapsed`, `played`, ambiente, **tutti i parametri di `S`** (cambiano per glide, carte, discesa, ciclo dei soli e invecchiamento), indice del modo, `V[]` (pos, periodo, muted, nota, bx, bp, sr), `attn`, `sunPhase`, `mRevealed`, `growT`, `mossT`, anelli (M, rot, ang0, stepBase, d, muted), `esc` (pcs, mi, motif, sd, shT, w, cyc), `bam[]` (ph), lo-fi (sezione, BPM, stazione, hold, `bT0/bDur/bA`, accordo corrente).

### 7.4 Eventi (ring con numero di sequenza e timestamp in tempo audio)

| Evento | Usato da | Equivalente sul web |
|---|---|---|
| `flash(i)` | orbite, boe, luci, pietre | `v.flash = 1` |
| `ripple(i)`, `wave(D, size)` | mare | `ripples.push`, `waves.push` |
| `mimoid(kind, x, p, dur, seed)` | solaris | `mimoids.push` |
| `ringStep(i, s, hit)` | mandala | `evq` |
| `escNote(d, canon, col)` | escher | `eq2` |
| `leaf(...)`, `drip(a, r)`, `bamClack(i)` | giardino | `leaves`, `dripV`, `b.cl` |
| `kick(v)`, `chord(v)`, `hat(v)`, `breath(t0, dur, a)`, `section(type)`, `station(i)` | lo-fi | `lo.vq`, `lo.bT0…`, testo di stato |
| `card(env, index, delta)`, `guest(word, d)`, `noticed`, `sessionEnded`, `blowDone`, `dream(modeIndex)` | interfaccia | `showCard`, `toast`, `stMode` |

Il nativo **non produce mai testo**. Emette indici e numeri, e Dart compone le frasi localizzate (`nm()`, "… sale piano", nomi dei modi, `escName`). Il ring sovrascrive gli eventi più vecchi: dopo ore a schermo spento Dart ritrova solo gli ultimi N, che bastano. Per esempio, la sabbia del mandala visibile corrisponde al massimo alle ultime 8000/(6·4) ≈ 334 deposizioni, per il tetto di L539.

### 7.5 Persistenza

All'avvio Dart legge `tdn-v2`, fonde con i default usando `take` (stessa semantica di L245-247) e passa il JSON al nativo. Salva poi da `alt_dump_state_json`:

- con debounce di 400 ms dopo un input dell'utente (come `save()`);
- ogni 5 s mentre lo stato cambia da solo (discesa, glide, invecchiamento);
- quando l'app passa in pausa e su ogni play/pausa.

Il JSON salvato ha la stessa struttura di `JSON.stringify(S)`.

---

## 8. Scene in Flutter

### 8.1 Regole di port

- Un `CustomPainter` per ambiente (`TerminalScene`, `SeaScene`, `SolarisScene`, `EscherScene`, `GardenScene`, `MandalaScene`, `LofiScene`), con le stesse funzioni e lo stesso ordine di disegno del JS. `overlays()` è condiviso.
- **Unità**: i px CSS diventano dp; si disegna a piena densità del dispositivo.
- **Tempo**: `t` = secondi del `Ticker`; `fdt = min(.1, Δ)`. `clk()` = tempo del motore + (adesso − istante dello snapshot) − latenza d'uscita, così gli eventi si vedono quando si **sentono**. Le fasi delle orbite si estrapolano come nel web (`v.pos + (t−last)·sp/v.period`, L973).
- **Stato solo visivo, in Dart**: `flash` che decade, `ripples`, granelli, `rainR`, `esc.fl`, `r.fl`, `lastS/lastT`, `lo.kf/cf/hf`, `lbv`, geometria per l'hit-test (`geo`, `tb`, `Rm`, `v.sx/sy`). Il `Math.random` dei disegni usa un `Random` di Dart.
- **Particelle con seme**: `rng(7)` consumato nell'ordine pioggia (240) → blob (6) → `lbk` (16) → `lbd` (9), e `rng(31)` per il muschio. Esistono porting in Dart di `hash` e `rng`, coperti dagli stessi test golden.

### 8.2 Da Canvas 2D a Flutter

| Canvas 2D | Flutter |
|---|---|
| `createLinearGradient` / `createRadialGradient` | `ui.Gradient.linear/radial`, con cache per frame quando i parametri non cambiano |
| `ellipse`, `arc(…,0,7)` | `Path.addOval`, `addArc`, cerchio completo quando l'arco supera 2π |
| `setLineDash` | utilità di tratteggio con `PathMetrics` |
| `clip('evenodd')` (L1091) | `Path.fillType = evenOdd` più `clipPath` |
| `globalAlpha` | alfa del `Paint` (modula anche lo shader) |
| migliaia di `fillRect` (rumore del nastro, muschio 1500, granelli fino a 8000) | `drawRawPoints` / `drawVertices` raggruppati per colore e alfa |
| `prefers-reduced-motion` | `MediaQuery.disableAnimations` (impostazione Android "Rimuovi animazioni") |
| `aria-label` del canvas | `Semantics(label: …)` con `ENV[x].aria` |

### 8.3 Esaltare senza cambiare

- **Dissolvenza tra scene.** Durante lo swipe la scena vicina si disegna dal `alt_preview` (sogno puro, stessi `V` iniziali che il nativo genererà) con opacità proporzionale al trascinamento. Al rilascio oltre la soglia parte `SwitchEnv`: la scena uscente continua per circa 1,6 s con il suo ultimo stato e sfuma, quella entrante sale. L'audio fa la dissolvenza incrociata da solo con i gate (τ 1,4 s, L389-390).
- **Parallasse** (giroscopio, `sensors_plus`): spostamento massimo di circa 8 dp con passa-basso, e una deriva che si ricentra da sola così che non conti come si tiene il telefono. Si spegne con "riduci animazioni", dalle impostazioni, a schermo spento e in modalità notte. Solo piani che esistono già:

  | Scena | Piano lontano | Piano vicino |
  |---|---|---|
  | lofi | dentro la finestra (cielo, luna, palazzi, luci, pioggia), ritagliato dalla cornice | parete, cornice, scrivania, lampada, radio, tazza |
  | terminal | sfondo e luce | orbite; pioggia in controfase |
  | mare | cielo e luna | linee del mare e boe (spostamento crescente con la profondità `p`) |
  | solaris | cielo e soli | oceano e mimoidi |
  | giardino | ghiaia | pietre e foglie: si sposta l'ombra già disegnata (L1096, L1116) |
  | escher | tassellazione | tribar e alone |
  | mandala | sfondo | anelli e sabbia (spostamento minimo) |

- **Modalità notte** (lo-fi oltre la Finestra, vedi §16, domanda 2): l'interfaccia scompare, uno strato nero aggiuntivo si somma al `dk` di L1200, il frame rate scende a 30 fps (il frame successivo si programma a 33 ms).
- **Schermo spento o app non visibile**: `Ticker` e sensori fermi, nessun disegno.
- **Icone di sistema**: scure su `giardino` ed `escher` (stessa regola della classe `.light`, L903), chiare altrove. `AnnotatedRegion<SystemUiOverlayStyle>`.
- **Colore d'accento** dalla scena corrente (`ColorScheme.fromSeed`, scuro, con transizione animata):

  | Scena | Colore |
  |---|---|
  | terminal | `core` = mix(DAWN, NEON, asse) |
  | mare | `moon` |
  | solaris | il sole dominante |
  | mandala | `g0` |
  | giardino | `moss` |
  | escher | `acc` |
  | lofi | `lamp` |

---

## 9. Interfaccia per smartphone

### 9.1 Strati (dal basso)

1. scena a tutto schermo (edge-to-edge, barre trasparenti);
2. riga di stato (`stMode`/`stTime`, sotto la barra di sistema);
3. carta obliqua e toast (sopra la mini-barra);
4. binario della Profondità (solo lo-fi, bordo destro);
5. mini-barra;
6. bottom sheet, oppure pannello laterale in orizzontale con larghezza ≥ 600 dp;
7. sovrapposizione iniziale "Entra nel sogno" (L50).

### 9.2 Mini-barra (traslucida, sopra l'inset di navigazione)

Play/pausa grande (48 dp o più, vibrazione leggera), nome dell'ambiente, cursore dell'asse con i suoi estremi. In lo-fi il cursore è la Profondità con le tacche delle 5 stazioni, accompagnata dal chip "Marea tra 21:30", "Discesa in pausa", "Discesa ferma" o "In marea" (stessi testi e `fmt` di L809). I puntini degli ambienti stanno appena sopra.

### 9.3 Bottom sheet

Material 3, sfondo semitrasparente con sfocatura (`BackdropFilter`; mentre è aperto la scena scende a 30 fps per contenere il costo della sfocatura). Le sezioni seguono l'ordine del web:

| Web | Sheet |
|---|---|
| Ambiente (griglia) | resta come griglia di accesso rapido, in alternativa allo swipe |
| Volume | Volume |
| Seme del sogno | campo di testo e "Sogna", più la riga "Ora: …" |
| Asse (Luogo/Rotta/…) | anche qui, duplicato della mini-barra |
| Discesa (solo lo-fi) | segmenti Ferma / 20 / 45 / 90 min con la nota |
| Atmosfera | cursori `ENV[x].sl`, interruttore "I due soli si alternano" (solaris), "Soffia via il mandala" (mandala) |
| Nastro | Usura con etichetta (L368) e "Il nastro invecchia" |
| Sessione (non lo-fi) | 25 / 50 / 90 / Infinita con la nota |
| Deriva | Carte oblique |
| Luoghi / Stazioni | chip dei preset |
| Non toccarmi | modalità zen, con la nota (`zenNote` adattata: niente "Esc" né "iPhone") |
| *(nuovo)* Impostazioni | Parallasse, Tieni lo schermo acceso (spento di default) |

### 9.4 Gesti

- **Tocco sulla scena** quando l'interfaccia è visibile: azione della scena come sul web (zittire orbite, boe, luci, pietre, anelli; invertire la scala di Escher; pausa della discesa in lo-fi) più `Poke`. Quando l'interfaccia è nascosta: la fa riapparire e basta, come esce dalla zen il web (L1209). Per la modalità notte vedi §16, domanda 3.
- **Swipe orizzontale** sulla scena: cambia ambiente, con dissolvenza (§8.3). Parte solo fuori da `MediaQuery.systemGestureInsets`, così non entra in conflitto con il gesto "indietro".
- **Binario della Profondità** (lo-fi): sottile, rientrato dell'inset dei gesti di sistema. Zona di esclusione (`View.setSystemGestureExclusionRects`, tramite il canale Kotlin) di 200 dp che segue il cursore, perché Android limita l'esclusione a 200 dp per bordo. Vibrazione leggera (`selectionClick`) a ogni stazione attraversata. Trascinare la Profondità fa ripartire la discesa da lì, come L919.
- **Mini-barra trascinata verso l'alto**: apre lo sheet.
- **Scomparsa automatica**: dopo 6 s senza interazione l'interfaccia sfuma in 1,2 s. Con lo sheet aperto o mentre si trascina non scompare.

### 9.5 Dettagli

- Tema scuro di default.
- Barlow 400/500 e Barlow Condensed 300/500 come asset (licenza OFL, file inclusi nel repository).
- Aree di tocco di almeno 48 dp; layout verificato a 360 dp di larghezza.
- Orientamento verticale; orizzontale permesso solo su schermi ≥ 600 dp.
- **Icona "Soglia"** (scelta l'8 dicembre 2026 fra tre proposte): un varco ad arco in una parete scura; oltre, un cielo di notte con la luna e colline lontane; sul pavimento, una luce calda. È un adaptive icon vettoriale (`res/drawable/ic_launcher_{background,foreground,monochrome}.xml`) con variante monocroma per le icone a tema di Android 13+, e lo stesso disegno serve allo splash (`splash_soglia.xml`).
- **Splash**: API SplashScreen di Android 12+, sfondo `#0d0a14`.

---

## 10. Android: background, notifica, focus, energia

- **`audio_service`**: foreground service di tipo `mediaPlayback`, MediaSession, notifica multimediale con play/pausa. Titolo = nome dell'ambiente; in lo-fi il sottotitolo è la stazione attuale ("Coperta · Marea tra 21:30"), aggiornato sull'evento `station` e ogni minuto. Pulsanti delle cuffie e del Bluetooth tramite la stessa sessione.
- **Manifest**: `FOREGROUND_SERVICE`, `FOREGROUND_SERVICE_MEDIA_PLAYBACK` (Android 14+), `WAKE_LOCK`, `POST_NOTIFICATIONS` (le notifiche di sessione multimediale ne sono esenti, ma lo chiediamo comunque). `minSdk 26`, `targetSdk 36`: l'edge-to-edge è già imposto dal sistema.
- **Focus audio** (`audio_session`):

  | Evento | Azione |
  |---|---|
  | perdita temporanea (chiamata) | Pausa (dissolvenza `arc`); ripresa automatica quando torna il focus, se stava suonando |
  | perdita temporanea con abbassamento (notifica) | `Duck`: guadagno dedicato dopo il master, −12 dB in 0,3 s, poi ritorno. Lo facciamo noi perché l'abbassamento automatico non è garantito sugli stream AAudio |
  | perdita definitiva (un'altra app multimediale) | Pausa senza ripresa |
  | `becomingNoisy` (cuffie scollegate) | Pausa |

- **Wake lock**: parziale, acquisito solo mentre suona e rilasciato in pausa, a fine sessione e alla perdita del focus. Lo schermo resta acceso solo con l'opzione dedicata (`wakelock_plus`).
- **Fine sessione** (non lo-fi): evento `sessionEnded` → toast, notifica in pausa, servizio fuori dal foreground.
- **Diagnostiche**: un file JSONL nella directory esterna privata dell'app, recuperabile con `adb pull`. Ogni 10 s: tempo audio, monotonic, xrun (`getXRunCount`), callback massimo e medio, carico, picco, profondità, stazione, sezione, battute. A ogni battuta: istante previsto e istante effettivo.

---

## 11. Persistenza, localizzazione, tabelle generate

### 11.1 Persistenza

- `tdn-v2`: JSON identico a `S` (fusione con `take`). La migrazione da `tdn-v1` non serve su mobile.
- `altrove-mobile-v1`: parallasse, schermo acceso, ultima versione del banco.

### 11.2 Localizzazione

- `flutter gen-l10n`, con `app_it.arb` come **template** e lingua predefinita, e `app_en.arb`.
- Lingua dal sistema; si ricade sull'italiano se la lingua non è supportata.
- Nell'ARB vanno: nomi, sottotitoli, assi, estremi, testi dei tocchi, descrizioni (`aria`), cursori, preset, carte, nomi dei modi, nomi delle note e dei modi di Escher (Do/Re… diventa C/D…), stazioni, sezioni, toast, testi di stato e di fine sessione.
- I **semi di default restano quelli italiani** anche in inglese, perché sono dati: determinano il suono.

### 11.3 Generazione dal riferimento

`tools/reference/gen-tables.mjs` estrae lo script dall'HTML ed esporta `ENV`, `S`, `LQ`, `STN`, `SEC`, `TR`, `DP`, `COMP`, `PMAJ`, `PMIN`, `TIERS`, `LOWER`, `NN`, `MODEN` e le palette delle scene. Genera:

- `native/src/gen/ref_tables.h`
- `lib/gen/ref_tables.g.dart`
- `lib/l10n/app_it.arb` (le chiavi scritte a mano per i testi del markup vengono unite)

Un test controlla che i file generati siano allineati al riferimento.

---

## 12. Verifica

### 12.1 Banco di prova sul riferimento (`tools/reference/`, Node 24)

- **`extract.mjs`** estrae lo `<script>` e applica patch testuali **minime e documentate**:
  - esporta le costanti del blocco;
  - sostituisce `Math.random` con due flussi con seme (dadi e rumore, §6);
  - inserisce una riga di log all'ingresso degli esecutori: `rh`, `loBass`, `loLead`, `loKick`, `loSnare`, `loHat`, `pop`, `drop`, `playTerm`, `playSea`, `seaWave`, `lap`, `solNote`, `boom`, `guestVoice`, `mallet`, `escNote`, `shepNote`, `gardenPad`, `kotoNote`, `shishi`, `drip`, `rake`, `rustle`, `whoosh`, più `nextSection` e `card`.
- **`fake-webaudio.mjs`**: un `AudioContext` finto che accetta tutto e fa avanzare `currentTime` a confini di quanto. Più uno stub di DOM per `$`, `localStorage` e `matchMedia`.
- **`golden.mjs`** produce `test_data/golden/*.json`:
  - hash e rng per circa 12 parole: i 7 semi di default, `sogno`, `ricordo`, stringa vuota, `Città ÀÈ`, `🌙 luna`, 60 caratteri;
  - sogni completi per ambiente;
  - `buildLofi`, `buildEsc`, `buildRings`;
  - tracce del compositore.
- **`render-chrome.mjs`** (`puppeteer-core` con il Chrome installato): carica il riferimento con `OfflineAudioContext` e `tick()` guidato da `suspend()` ogni 0,1 s. Produce WAV di 60 s per ambiente e per stazione, con statistiche di livello: è il riferimento per il livello C.

### 12.2 Matrice dei test

| Test | Strumento | Criterio |
|---|---|---|
| `hash`/`rng` | `flutter test` + test C++ (host, MSVC/CMake dell'SDK) | Uguaglianza esatta con i golden |
| Sogni e strutture con seme | idem | Uguaglianza esatta (anche `buildRings` con il sort di V8) |
| Normalizzazione del seme (trim, minuscole, UTF-16, `\p{L}`) | `flutter test` | Uguale a JS sui casi limite |
| Automazioni `AudioParam` | C++ | Curve uguali alle formule della specifica (errore < 1e-6) e ai golden di Chrome |
| Biquad, panner, waveshaper, delay, oscillatori | C++ | Risposta in frequenza uguale alla specifica; aliasing degli oscillatori sotto −60 dB fino a 8 kHz |
| Compressore e normalizzazione del convolver | C++ contro Chrome | Livello su segnali di prova entro ±0,5 dB |
| Assenza di NaN e Inf, denormali, clip | C++ | Mai NaN; clamp di sicurezza mai attivato |
| **Traccia del compositore lo-fi** | `altrove_sim` contro traccia JS | 500 battute × profondità {.02, .26, .5, .74, .98} (le 4 richieste più la Marea) × 2 semi, più una traiettoria di discesa: **eventi identici** (sezioni, ogni nota) |
| Densità per battuta | `altrove_sim` | Cassa, rullante, hi-hat, basso, melodia e Rhodes per battuta uguali a quelli del JS (identici, per costruzione, a parità di dadi) |
| Invarianti lo-fi | `altrove_sim` | Nessuna sezione `brk` o `intro` che **inizi** con d ≥ .35; nessun fill o stop con d ≥ .35; BPM = 76−28d; battute equidistanti |
| Tracce degli altri ambienti | `altrove_sim` | Eventi identici per 10 minuti simulati |
| Render offline di 60 s per ambiente e per stazione | `altrove_render` | Nessun NaN; picco < 0 dBFS; RMS e picco al secondo entro ±1,5 dB dal render di Chrome; **Scrivania−Marea ≈ 7 dB** (±1,5 dB, rispetto al valore misurato su Chrome) |
| Tabelle generate | Node | Allineate al riferimento |
| Scene | golden image di Flutter (stato e tempo fissi) | Confronto visivo affiancato con screenshot di Chrome nello stesso stato |
| UI | test dei widget | Layout a 360 dp, aree di tocco ≥ 48 dp, sheet e pannello laterale |
| **Dispositivo: 60 min a schermo spento** in lo-fi con discesa a 45 min | log diagnostico | 0 xrun; nessun blocco di silenzio (il fruscio del nastro non scende mai sotto −60 dBFS, quindi un blocco a −100 dBFS è un buco); scarto tra battute ≤ 1 campione; profondità .98 raggiunta a ≈ 43 min (partendo da .02: 0,96 × 45 min) e Marea che continua per i 17 min successivi |

---

## 13. Budget di prestazioni

L'obiettivo è **≤ 15% di CPU con schermo spento** su un telefono di fascia media (classe Snapdragon 6 o Dimensity 7000), misurato con `top`, dove 100% = un core. Le diagnostiche del motore danno anche il carico di render (tempo di render / durata del buffer).

| Voce | Stima a priori | Leve |
|---|---|---|
| Riverbero (IR fino a 12 s, stereo) | 3-5% | Coda partizionata sul worker, pffft con NEON |
| Grafo statico (circa 40 oscillatori, circa 12 sorgenti di rumore, circa 30 biquad) | 3-6% | Salto dei sottografi silenti (§4.2); coefficienti per blocco quando i parametri sono fermi |
| Voci (picchi lo-fi: 60-100) | 2-5% | Liberazione rapida a fine nota; esecutore del banco = buffer source + gain |
| Compressore, nastro, eco | circa 1% | |

Il rischio principale è il thread audio che gira sui core piccoli (A55) in modalità risparmio: è di circa 3 volte più lento. Si misura nella fase 2, prima di portare gli ambienti.

**Misure della fase 2 sul telefono di riferimento** (motorola edge 60, Dimensity 7300: 4×A78 a 2,5 GHz e 4×A55 a 2,0 GHz, Android 17):
- Uscita Oboe in modalità risparmio: callback da circa 2060 campioni (43 ms), latenza d'uscita 192 ms, 0 xrun.
- Benchmark sintetico pesante (`altrove_bench`, più gravoso di un ambiente reale): 23,9% di un core grande, ma **82% di un core piccolo**.
- Conseguenza: nella fase 3, prima di portare gli ambienti pesanti, misurare il grafo vero e, se serve, applicare il salto dei sottografi silenti e le versioni vettoriali NEON dei kernel più costosi (biquad, oscillatori, FFT).

---

## 14. Struttura del repository

```
altrove/
├─ docs/ARCHITECTURE.md
├─ reference/altrove-riferimento.html          # fonte di verità, non si modifica
├─ packages/altrove_engine/                    # plugin FFI (flutter create --template=plugin_ffi)
│  ├─ src/
│  │  ├─ core/        rng, js_math, v8_sort, ring SPSC, seqlock
│  │  ├─ wa/          context, param, node, oscillator(+periodic_wave), biquad, gain, panner,
│  │  │               waveshaper, delay, convolver, compressor, buffer_source, voice, graph
│  │  ├─ world/       state, world (tick), apply, dream, cards, graph_build, reverb_ir, tape
│  │  ├─ envs/        terminal, mare, solaris, mandala, giardino, escher, lofi/{harmony,form,composer,players,bank,bank_cache}
│  │  ├─ bridge/      altrove_engine.h, api.cpp, snapshot, events, commands
│  │  ├─ io/          oboe_output, offline_output, (miniaudio_output: solo sviluppo)
│  │  ├─ diag/        diagnostics
│  │  └─ gen/         ref_tables.h   (generato)
│  ├─ third_party/    oboe (prefab), pffft, FFTConvolver
│  ├─ tests/          test C++ (doctest), build per l'host con CMake
│  ├─ tools/          altrove_sim, altrove_render
│  └─ lib/            bindings.g.dart (ffigen), engine.dart, snapshot.dart, events.dart, clock.dart
├─ lib/
│  ├─ main.dart, app.dart
│  ├─ core/           js_math.dart, rng.dart, seed.dart
│  ├─ model/          app_state.dart (S + take), mobile_prefs.dart, persistence.dart
│  ├─ gen/            ref_tables.g.dart   (generato)
│  ├─ scenes/         scene.dart, overlays.dart, canvas_ext.dart, parallax.dart, hit_test.dart,
│  │                  terminal/sea/solaris/escher/garden/mandala/lofi _scene.dart
│  ├─ ui/             shell, env_pager, mini_bar, control_sheet, side_panel, sections/…, depth_rail,
│  │                  status_line, oblique_card, toast, auto_hide, night_mode, theme
│  ├─ platform/       audio_handler, audio_focus, system_ui, keep_awake, haptics, motion
│  └─ l10n/           app_it.arb (template), app_en.arb
├─ assets/fonts/      Barlow-*.ttf, BarlowCondensed-*.ttf (+ OFL.txt)
├─ android/           MainActivity.kt (AudioServiceActivity + canale altrove/system), manifest, icone
├─ test/              test Dart (golden, modello, l10n, widget, scene)
├─ test_data/golden/  JSON e WAV di riferimento (i WAV grandi fuori da git, rigenerabili)
└─ tools/reference/   extract, fake-webaudio, golden, gen-tables, render-chrome (Node)
```

Dipendenze Dart: `ffi`, `ffigen` (dev), `audio_service`, `audio_session`, `shared_preferences`, `path_provider`, `sensors_plus`, `wakelock_plus`, `flutter_localizations` e `intl`. Niente librerie di gestione dello stato: bastano `ChangeNotifier` e `ValueListenable`.

---

## 15. Piano per fasi

| Fase | Contenuto | Consegna e criterio di uscita |
|---|---|---|
| 1 | Questo documento | Approvazione |
| 2 | Banco di prova Node e golden; scheletro del plugin FFI; `rng`/`hash` in Dart e C++; mattoni Web Audio; uscita Oboe e offline; diagnostiche | Test dei mattoni verdi, golden di hash e rng verdi, prima misura di CPU sul dispositivo. **Stato (8 dicembre 2026):** fatto tutto, tranne la misura sul dispositivo, perché non c'è un telefono collegato. Sull'host il benchmark sintetico pesante usa l'11,7% di un core |
| 3 | **Terminal** completo: grafo statico, voci, `tick`, carte, sessione e arco, nastro; scena; shell mobile (mini-barra, sheet, swipe con un solo ambiente reale, scomparsa automatica, edge-to-edge) | APK di debug da provare; traccia Terminal identica; render entro le tolleranze. **Mi fermo per mostrartelo** |
| 4 | **Lo-fi** completo (banco e cache, forma, discesa, esecutori), poi mare, solaris, mandala, giardino, escher | Tracce identiche, invarianti, test dei 7 dB, scene **Stato (8 dicembre 2026):** fatto, tranne la cache su disco del banco.
  - Tracce identiche al riferimento in 26 scenari: circa 250.000 chiamate, di cui 10 lo-fi da 500 battute per 5 profondità e 2 semi, più una discesa.
  - Banco identico al bit (58 buffer). Invarianti lo-fi verdi.
  - Render contro Chrome: SNR tra 61,8 e 93 dB per tutti gli ambienti.
  - Scrivania−Marea a regime: 7,5 e 8,1 dB di picco (6,5 e 6,8 dB di RMS), identico a Chrome.
  - Correzione emersa nel confronto: i conteggi dei canali seguono le connessioni attive, come in Chromium (§4.2).
  - Sul telefono, lo-fi a schermo spento usa circa il 28% di un core. |
| 5 | `audio_service`, notifica, focus, wake lock, persistenza completa, modalità notte, parallasse | Test di 60 min sul dispositivo superato |
| 6 | Rifinitura dell'interfaccia, inglese, icona e splash, build di release | APK e AAB firmati con chiave di debug, ABI arm64-v8a, armeabi-v7a, x86_64 |

---

## 16. Decisioni (approvate l'8 dicembre 2026)

Tutte e otto le proposte qui sotto sono state approvate così come sono scritte. Resta da sapere quale telefono di riferimento si userà per la misura della CPU (punto 7).

1. **Oboe** al posto di miniaudio per l'uscita (§4.4). Miniaudio solo, eventualmente, per una build Windows di sviluppo. *Consiglio: sì.*
2. **Soglia della modalità notte**: "oltre la stazione Finestra" letto come **d ≥ 0,74** (il punto del preset Finestra), con transizione fino a 0,86. In alternativa, solo nella zona Marea (d ≥ 0,86).
3. **Tocchi con l'interfaccia nascosta.** Proposta:
   - in modalità normale il primo tocco fa solo riapparire l'interfaccia, come la zen del web;
   - in **modalità notte** il tocco mette in pausa o fa ripartire la discesa (con un toast attenuato) **senza** far riapparire l'interfaccia, e i comandi si richiamano trascinando dal basso.
   Così il gesto "tocco = pausa della discesa" funziona proprio quando serve, cioè al buio.
4. **Swipe con dissolvenza** (le scene non scorrono come pagine), come chiesto in "sfumano l'una nell'altra".
5. **Lingua**: segue il sistema, con l'italiano come predefinito. Niente selettore nell'app per ora. I semi di default restano italiani in tutte le lingue.
6. **Sezioni a cavallo di 0,35**: si segue il web (una pausa o un'introduzione già cominciata finisce). Il test verifica che non ne **inizino** oltre la soglia.
7. **Misura del 15% di CPU**: `top` di Android, 100% = un core, schermo spento, su un dispositivo di fascia media di riferimento. Mi serve sapere quale telefono userai: ora non ne vedo collegati.
8. **`minSdk 26`** (Android 8.0).

## 17. Rischi noti

- **CPU sui core piccoli** in modalità risparmio (§13): si misura nella fase 2.
- **Dettagli di Chromium** (normalizzazione delle `PeriodicWave` e del convolver, compressore): vanno riportati dal sorgente di Chromium e verificati contro i render di Chrome. Senza questi i livelli divergerebbero di qualche dB.
- **Determinismo dell'ordine di consumo dei dadi**: 155 punti da portare senza errori. Lo mitigano i test di traccia, che indicano il primo evento che diverge.
- **Produttori aggressivi** che chiudono i servizi in background (alcuni Xiaomi e Huawei): fuori dal nostro controllo. Prevediamo una nota nell'app se le diagnostiche rilevano un'interruzione.
- **Banco di prova**: le patch testuali al riferimento devono restare minime. Un test verifica che, tolte le patch, lo script estratto sia byte per byte quello del file.
