# Filtro, envolvente, EQ y salida {#cadena}

## FILTER {#filtro}

Cada capa tiene un filtro estéreo por voz con catorce tipos. Los filtros de estado variable (SVF, diseño de Simper) se mantienen estables aunque modules el corte a velocidad de audio.

| Tipo | Cómo funciona | Res controla |
| --- | --- | --- |
| LPF | Paso bajo SVF en cascada | Resonancia de la última etapa |
| HPF | Paso alto SVF en cascada | Resonancia |
| BPF | Paso banda de ganancia unidad | Estrechez de la banda |
| Notch | Banda eliminada | Estrechez |
| Peak | Campana a la frecuencia de corte | Ganancia, hasta +18 dB |
| Low Shelf | Estante de graves | Ganancia, hasta +18 dB |
| High Shelf | Estante de agudos | Ganancia, hasta +18 dB |
| All-Pass | Cambia la fase sin cambiar el nivel; útil modulado | Agudeza del giro de fase |
| Ladder | Escalera de 4 polos (24 dB/oct) con saturación de entrada, estilo transistor | Realimentación hasta la autooscilación |
| Comb | Filtro peine: un retardo de 1/corte con realimentación. Afinado a Cutoff, no a la nota | Realimentación (hasta 0,97) |
| Formant | Tres bandas en las frecuencias de las vocales; Cutoff recorre A → E → I → O → U | Estrechez de los formantes |
| Phaser | Cuatro pasatodos escalonados mezclados con la señal directa | Realimentación |
| Friction | Masa sobre una cinta que se pega y se suelta (ver *Filtros Friction y Spring*) | Fricción seca |
| Spring | Masa con muelle no lineal endurecido | Menos amortiguación, más no linealidad |

| Parámetro | Rango (defecto) | Qué hace |
| --- | --- | --- |
| Filter Type | Los 14 tipos (LPF) | Tipo. |
| Filter Slope | 12, 24, 36, 48 dB (12) | Número de etapas en LPF, HPF, BPF, Notch y All-Pass. Los demás tipos tienen pendiente fija. |
| Cutoff | 20 Hz – 20 kHz (20 kHz) | Corte o centro. Modulable por nota. |
| Res | 0–100 % (10 %) | Ver tabla anterior. |
| LPG Mode | Amp, Amp + Filt (Amp) | *Amp + Filt*: la envolvente también abre el filtro, como un *low pass gate* de Buchla. El corte real va de 20 Hz (envolvente a 0) hasta Cutoff (envolvente a 1). |

Para afinar el filtro a la nota, crea una ruta *Keytrack → Cutoff*. Comb con la ruta de keytrack y Res alta convierte cualquier motor sin altura en una cuerda pulsada.

## ENV GEN {#envolvente}

Una envolvente por capa y por nota controla el volumen (y el filtro en modo LPG). Su salida también es la fuente *Lane Env* de la matriz. Tiene cuatro modos:

**ADSR.** Envolvente clásica con retardo y curvas por tramo.

**Vactrol.** Simula un optoacoplador (una lámpara frente a una fotorresistencia), el corazón de los *low pass gates*. Tiene dos componentes, una rápida y una lenta, cada una con su subida y bajada. La **memoria** imita la fotorresistencia real: cuanto más se ha iluminado recientemente, más tarda en apagarse (hasta cinco veces más). Toca notas rápidas y las colas se alargan solas.

**LFO.** La envolvente es un LFO por nota que empieza en fase 0: trémolos, pulsos, *gates* rítmicos libres.

**VENV.** La envolvente es una de las cuatro formas dibujadas de la página MODULATORS, con un tiempo propio para esta capa.

| Parámetro | Modo | Rango (defecto) | Qué hace |
| --- | --- | --- | --- |
| Env Mode | — | ADSR, Vactrol, LFO, VENV (ADSR) | Modo. |
| Env Sub Mode | Todos | Sustain, One-Shot, Sustain-Loop (Sustain) | *One-Shot*: ignora el final de la nota (percusión). *Sustain-Loop*: en VENV repite la zona de sostenido. |
| Delay | ADSR | 0–2000 ms (0) | Espera antes del ataque. |
| Attack | ADSR | 0,3 ms – 10 s (5 ms) | Subida. Arranca desde el nivel actual: no hay clics al repetir notas. |
| Decay | ADSR | 1 ms – 10 s (300 ms) | Caída hasta Sustain. |
| Sustain | ADSR | 0–100 % (80 %) | Nivel mientras mantienes la nota. |
| Release | ADSR | 1 ms – 15 s (400 ms) | Cola al soltar. |
| Att / Dec / Rel Curve | ADSR | Lin, Exp, Log (Lin / Exp / Exp) | Forma de cada tramo. *Exp* en caídas suena natural. |
| Rise Fast / Fall Fast | Vactrol | 0,5–500 ms (5) / 1–2000 ms (80) | Componente rápida. |
| Rise Slow / Fall Slow | Vactrol | 5–2000 ms (120) / 20–8000 ms (900) | Componente lenta: la cola. |
| Vac Mix | Vactrol | 0–100 % (50 %) | Peso de la componente lenta. |
| Memory | Vactrol | 0–100 % (30 %) | Efecto memoria. |
| Vac Shape | Vactrol | 0–100 % (40 %) | Curvatura de la respuesta de la lámpara: más alto, más «pop» y colas más finas. |
| Vac Drift | Vactrol | 0–100 % (10 %) | Variación aleatoria de tiempos por nota, hasta ±35 %. |
| Env LFO Rate | LFO | 0,05–40 Hz (2) | Velocidad. |
| Env LFO Shape | LFO | Sine, Triangle, Saw Down, Square, Ramp Up (Sine) | Forma. *Saw Down* da pulsos percusivos. |
| Env VENV Shape | VENV | VENV 1–4 (VENV 1) | Forma que se usa. |
| Env VENV Time | VENV | 0,01–30 s (1) | Duración de la forma en esta capa (independiente del Time de la VENV). |

La **velocidad MIDI** siempre escala el nivel de forma lineal. La fuente *Velocity* de la matriz permite además llevarla a cualquier otro destino.

## EQ de capa {#eq}

Un ecualizador estéreo de cinco bandas en el bus de la capa: paso alto, estante de graves, campana media, estante de agudos y paso bajo. En la curva puedes arrastrar los nodos; la rueda cambia la Q de la banda media o la pendiente de los filtros. **EDIT** abre un editor grande.

| Parámetro | Rango (defecto) |
| --- | --- |
| EQ On | On/Off (On) |
| EQ HPF / HPF Slope | 20 Hz – 2 kHz (20) / 12–48 dB (12) |
| EQ Low Freq / Low Gain | 20 Hz – 1 kHz (120) / ±18 dB (0) |
| EQ Mid Freq / Mid Gain / Mid Q | 100 Hz – 10 kHz (1 kHz) / ±18 dB (0) / 0,2–8 (1) |
| EQ High Freq / High Gain | 1–18 kHz (6 kHz) / ±18 dB (0) |
| EQ LPF / LPF Slope | 200 Hz – 20 kHz (20 kHz) / 12–48 dB (12) |

### Snapshots y morph {#eq-morph}

El EQ guarda hasta **cuatro curvas** (snapshots A–D):

1. Ajusta una curva en A.
2. Selecciona B: la primera vez, B copia la curva actual. Modifícala.
3. Repite con C y D si quieres.
4. **EQ Morph** (0–100 %) recorre los snapshots usados en orden A → B → C → D, interpolando frecuencias de forma logarítmica y ganancias de forma lineal.

Al elegir un snapshot el morph se coloca sobre él, para que oigas lo que editas. **RST** vuelve a un único snapshot plano. EQ Morph es un destino de modulación (con fuentes globales): un LFO lento sobre él da filtrados de varias bandas que se mueven a la vez.

## OUTPUT {#salida}

| Parámetro | Rango (defecto) | Qué hace |
| --- | --- | --- |
| Level | −60 – +12 dB (0) | Volumen de la capa. Modulable por nota. |
| Pan | −1 – +1 (0) | Panorama de la capa. |
| Width | 0–2 (1) | Anchura M/S: 0 mono, 1 natural, 2 lados al doble. |
| Voice Spread | −1 – +1 (0) | Coloca cada voz en una posición estéreo fija según el orden de las notas (izquierda, derecha, centro-izquierda…). El signo invierte el lado. Un acorde se abre como una sección. |
| Bass Mono | 0–500 Hz (0 = off) | Por debajo de esta frecuencia la capa es mono. |
| Drive | 0–100 % (0) | Saturación del bus de la capa, con ganancia de hasta ×15 y compensación de nivel. |
| Drive Flavour | Tape, Clip, Fold, Transformer, Wavefolder (Tape) | Ver tabla. |
| FX1 / FX2 / FX3 Send | −60 – 0 dB (−60 = off) | Envío a los buses A, B y C (post-fader). |

| Flavour | Carácter |
| --- | --- |
| Tape | Tangente hiperbólica con asimetría: armónicos pares, cálido, comprime suavemente. |
| Clip | Recorte duro: agresivo, digital. |
| Fold | Plegado sinusoidal: al subir, la onda se dobla sobre sí misma y aparecen armónicos metálicos. |
| Transformer | Saturación con el «hombro» redondeado de un transformador: densa, armónicos impares. |
| Wavefolder | Plegado triangular múltiple, estilo West Coast: muy brillante, cambia de timbre con el nivel de entrada. |

Pan, Width, Drive, los envíos y EQ Morph actúan sobre el bus de la capa, así que solo aceptan modulación de fuentes globales. La matriz marca en rojo una ruta que no puede tener efecto.

# Modulación {#modulacion}

Caosmo tiene 12 moduladores y 16 rutas, todos en la página MODULATORS. Hay dos formas de conectar:

- **ASSIGN**: pulsa ASSIGN en un modulador y haz clic en cualquier control. Esc cancela.
- **Clic derecho → Modulate with…** en el control de destino.

Las dos crean una ruta en la matriz, donde puedes afinar su cantidad, curva y comportamiento.

**Global y Poly.** Un modulador *Global* es una única instancia compartida por todas las notas: perfecto para movimientos de conjunto y para destinos del bus o del master. Un modulador *Poly* tiene una copia independiente por nota, que empieza con la nota: cada voz se mueve por su cuenta.

## LFO ×4 {#lfo}

![LFOs](img/lfos.jpg)

| Parámetro | Rango (defecto) | Qué hace |
| --- | --- | --- |
| On | On/Off (On) | Activa el LFO. |
| Wave | Sine, Triangle, Saw Up, Saw Down, Pulse, Random S&H, Random Smooth, Perlin, Brownian, Geo Brownian, Noise Ring, Markov (Sine) | Forma. *Random S&H*: escalones aleatorios. *Random Smooth*: aleatorio interpolado. *Perlin*: ruido de gradiente de dos octavas, orgánico. Las cuatro últimas tienen memoria (ver *Ondas de LFO con memoria*). |
| Rate | 0,01–50 Hz (1) | Velocidad libre. Modulable. |
| Sync | Free, Host (Free) | *Host*: sincronizado con la posición del DAW (en modo Global y con el transporte en marcha, sigue la regla). |
| Division | 8 bars … 1/32, 1/4T, 1/8T, 1/16T, 1/4D, 1/8D (1/4) | Duración de un ciclo en Host. La modulación de Rate lo multiplica por potencias de 2. |
| Level | 0–100 % (100 %) | Amplitud. Modulable. |
| Phase | 0–100 % (0) | Fase inicial (y desfase en Host). |
| Slew | 0–100 % (0) | Suaviza los saltos de Pulse y S&H. |
| Skew | 0–100 % (50 %) | Desplaza el punto medio del ciclo: un triángulo se vuelve sierra; un pulso cambia su ancho. |
| Atk Fade | 0–5000 ms (0) | Entrada gradual del LFO tras la nota. |
| Rel Fade | 0–5000 ms (0) | Salida gradual al soltar. |
| Mode | Global, Poly (Global) | Una instancia o una por nota. |
| Retrig | On/Off (Off) | Reinicia la fase con cada nota. |
| Dist | Las 10 distribuciones (Uniform) | Distribución de los valores de Random S&H, Random Smooth y las ondas con memoria. |

### Enlaces (LINK) {#lfo-link}

Los LFO 1 y 3 pueden mandar sobre los siguientes. Los seguidores toman la velocidad del maestro pero conservan su forma, Level y Skew. Los enlaces y el Loop Lock están en el panel **LFO LOOP**, arriba de la página, con un osciloscopio que dibuja juntos los LFOs enlazados.

| Link | Grupo |
| --- | --- |
| Dual (LFO 1 o 3) | El LFO y el siguiente: 1–2 o 3–4. |
| Quad (LFO 1) | Los cuatro. |

| Link Mode | Relación de cada seguidor k (1, 2, 3…) |
| --- | --- |
| Sync | Misma fase que el maestro. |
| Phase | Fases repartidas: k/n de ciclo de desfase. Ideal para movimientos en abanico y paneos circulares. |
| Divide | Velocidad maestro ÷ (k+1): polirritmos 1:2:3:4. |
| Pendulum | Los seguidores impares recorren cada ciclo al revés. |
| Mirror | Los seguidores impares invierten su salida. |

### Loop Lock {#lfo-loop}

Las formas aleatorias normalmente no se repiten. **Loop Lock** reinicia su generador cada cierto tiempo, así que la misma secuencia aleatoria vuelve una y otra vez: azar con forma de *riff*.

| Parámetro | Rango (defecto) |
| --- | --- |
| LFO Loop Lock | On/Off (Off) |
| LFO Loop Len | 0,25–16 s (4); modulable |
| LFO Loop Sync | Free, Host (Free) |
| LFO Loop Division | 1/4 bar, 1/2 bar, 1/2T bar, 3/4 bar, 1 bar, 1T bar, 1,5 bars, 2, 3, 4, 6 u 8 bars (1 bar) |

## VENV ×2 {#venv}

![Editor de VENV](img/venvs.jpg)

Las VENV son envolventes dibujables: una forma libre que se recorre en un tiempo dado, con zonas de ataque, caída, sostenido y release.

**Editor.** En modo **LINES** arrastras puntos; doble clic añade uno; clic derecho lo borra o cambia la curvatura del tramo; Alt ajusta a la rejilla; la rueda hace zoom; Shift + arrastrar desplaza la vista. En modo **FREE** dibujas a mano alzada. El menú de formas tiene **100 formas de fábrica** en diez bancos (A–J) y tus formas guardadas.

| Parámetro | Rango (defecto) | Qué hace |
| --- | --- | --- |
| On | On/Off (On) | Activa la VENV. |
| Time | 0,01–30 s (2) | Duración total. Modulable. |
| Sync / Division | Free, Host / divisiones de LFO (Free / 1 bar) | Duración en tiempo musical. |
| Level | 0–100 % (100 %) | Amplitud. Modulable. |
| Attack / Decay / Sustain / Release Lvl | 0–2 (1) | Escala cada zona sin redibujar. |
| Attack Pt / Decay Pt / Sus-Rel Pt | 0–100 % (15 / 40 / 70 %) | Límites de las zonas sobre la forma. |
| Mode | 1-Shot, Sustain, Sustain-Loop (Sustain) | *1-Shot*: recorre toda la forma. *Sustain*: se detiene al inicio de la zona Sus-Rel hasta soltar. *Sustain-Loop*: repite la zona de sostenido (banda amarilla) mientras mantienes la nota. Con Decay Pt a 0 y Sus-Rel Pt al 100 % repite la forma entera: un LFO dibujado. |
| Voicing | Global, Poly (Poly) | Una por nota o compartida. |
| Retrig | On/Off (On) | Reinicia con cada nota. |

Una VENV larga en 1-Shot sobre un parámetro de caos es la forma más directa de escribir la «historia» de un sonido.

## Atractores ×4 {#atractores}

![Atractores](img/attractors.jpg)

Moduladores que siguen la trayectoria de un atractor extraño: lisos, sin repetición y con correlación entre sus tres coordenadas. El retrato 3-D giratorio muestra la órbita.

| Type | P1 | P2 | Carácter |
| --- | --- | --- | --- |
| Lorenz | σ 5–20 | ρ 20–45 | Dos lóbulos: la señal salta entre dos zonas de forma impredecible. |
| Rossler | a 0,1–0,3 | c 4–9 | Espiral casi periódica con saltos esporádicos. |
| Chua | α 8–11 | β 12–18 | Doble espiral: alterna entre dos centros. |
| Duffing | γ 0,2–0,6 | δ 0,1–0,4 | Oscilación forzada con saltos entre pozos; Z sigue la fuerza. |
| Sprott B | a 0,6–1,4 | b 0,5–1,5 | Atractor simétrico y suave. |
| Henon … ACT | | | Siete tipos nuevos de la versión 0.5: ver *Atractores nuevos*. |

| Parámetro | Rango (defecto) | Qué hace |
| --- | --- | --- |
| On | On/Off (On) | Activa el atractor. |
| Type | Los 12 tipos (1 Lorenz, 2 Rossler, 3 Chua, 4 Duffing) | Sistema. |
| Rate | 0,01–20 Hz (0,5) | Velocidad. Modulable. |
| Sync / Division | Free, Host / divisiones (Free / 1 bar) | Velocidad ligada al tempo. |
| P1 / P2 | 0–100 % (50 %) | Coeficientes (ver tabla). |
| Smooth | 0–100 % (20 %) | Suavizado de la salida. |
| Level | 0–100 % (100 %) | Amplitud. Modulable. |
| Out | X, Y, Z, Blend (X) | Coordenada usada. |
| Mode | Global, Poly (Global) | En Poly cada nota tiene su propio atractor con su propia semilla. |
| Retrig | On/Off (Off) | Reinicia con cada nota. |

Un atractor que modula el Rate de otro atractor (o de un LFO) crea sistemas acoplados: la categoría *Weather Systems* está construida así.

## Matriz ×16 {#matriz}

![Matriz, keytrack y macros](img/matrix.jpg)

Cada ruta lleva una fuente a un destino con su propio procesado. La **x** del final de la fila borra la ruta; el botón **CC** de la fila activa el aprendizaje del controlador para esa ruta.

| Parámetro | Rango (defecto) | Qué hace |
| --- | --- | --- |
| Source | 37 fuentes (None) | Origen de la modulación. |
| Dest | Destinos por grupos (None) | Parámetro que se modula. |
| Amount | −1 – +1 (0) | Cantidad. ±1 recorre todo el rango del destino. |
| Polarity | Auto, Unipolar, Bipolar (Auto) | *Auto* respeta la naturaleza de la fuente (LFO, atractores, keytrack, pitch bend y Note Random son bipolares; el resto, unipolares). *Unipolar* / *Bipolar* la convierten. |
| Curve | Linear, Exp, Log, S-Curve (Linear) | Respuesta. *Exp*: más detalle en valores bajos (ideal para velocidad). *Log*: más rápido al principio. *S-Curve*: suaviza los extremos. |
| Lag | 0–1000 ms (0) | Suavizado: convierte escalones en rampas. |
| Fade In | 0–5000 ms (0) | La ruta entra gradualmente tras el inicio de la nota (vibrato retardado). |
| Fade Out | 0–5000 ms (0) | La ruta se retira gradualmente al soltar. |
| Jitter | 0–100 % (0) | Añade una variación aleatoria suavizada. |
| Quant | Off, Semitone, Major, Minor, Penta, Chromatic (Off) | Solo en destinos *Pitch* de capa: redondea la modulación a semitonos o a los intervalos de la escala, contados desde la nota tocada. |
| CC | 0–127 (1) | Número de controlador cuando la fuente es *CC*. |

### Fuentes {#matriz-fuentes}

| Grupo | Fuentes | Por nota |
| --- | --- | --- |
| LFOs | LFO 1–4 | Si están en Poly |
| VENV | VENV 1–2 | Si están en Poly |
| Atractores | Attractor 1–4 | Si están en Poly |
| Envolventes | Lane 1–3 Env | Sí |
| MIDI | Velocity, Release Vel, Keytrack, Mod Wheel, Aftertouch, Pitch Bend, Expression (CC 11), Sustain (CC 64), CC | Velocity, Release Vel y Keytrack sí |
| MPE | MPE Pressure, MPE Slide (CC 74), MPE Bend | Sí |
| Macros | Macro 1–5 | No |
| Disparos | Trig 1–2 | No |
| Otros | Note Random (un valor aleatorio fijo por nota, con la distribución de *Note Random Dist*) | Sí |

### Destinos {#matriz-destinos}

| Grupo | Destinos |
| --- | --- |
| Capa 1–3 (por nota) | Pitch, Fine, Cutoff, Res, Level, V.Spread, Sub1 Lev, Sub2 Lev, Motor 1–6, Env Att, Env Dec, Env Sus, Env Rel |
| Capa 1–3 (solo global) | Pan, Width, Drive, FX1–3 Send, EQ Morph |
| Moduladores | LFO 1–4 Rate y Level, VENV 1–2 Time y Level, Attr 1–4 Rate y Level |
| Disparos | Trig 1–2 Rate y Prob |
| Global | LFO Loop Len, Glide |
| Master | Master Low Gain, Mid Gain, High Gain, Sat Drive, Sat Mix, Comp Thresh, Master Width, Output Gain |
| FX | FX A/B/C Level y P1–P6 de cada una de las 12 ranuras (A1–C3 e I1–I3), con los nombres de parámetro del efecto de cada ranura |

### Luces de estado {#matriz-luces}

| Luz | Significado |
| --- | --- |
| Verde | La ruta está activa. |
| Azul | Bucle de modulación: un modulador se modula a sí mismo a través de otros. Funciona, pero puede volverse inestable. |
| Ámbar | El destino es un *Motor N* que el motor actual no tiene (por ejemplo Motor 5 en Chua). |
| Roja | Fuente por nota hacia un destino global: la ruta no tiene efecto. |

## Keytrack {#keytrack}

Una curva dibujable que convierte la nota MIDI (de 0 a 127) en un valor de modulación. Doble clic añade un punto y clic derecho lo borra. La fuente *Keytrack* entrega ese valor. Por defecto es una recta, pero puedes hacer que solo las notas agudas modulen, que el centro del teclado sea neutro o que cada zona tenga un comportamiento distinto. La categoría *Strata* usa curvas que vuelven inestables las notas altas.

## Macros {#macros}

Cinco controles globales (0–100 %) en la barra inferior (M1–M5), pensados para tocar y automatizar. *Clic derecho en un control → Send to Macro* crea la ruta directamente. La vista **MACROS** de la página MATRIX muestra qué mueve cada una. Todos los presets de fábrica tienen las cinco macros asignadas a algo audible.

## MIDI, MIDI Learn y MPE {#mpe}

- **MIDI Learn**: clic derecho en un control → *MIDI / MPE → MIDI Learn* y mueve un controlador. Caosmo crea una ruta *CC* en la matriz, así que se guarda con el preset y puedes ajustar su cantidad y curva.
- **Canal por capa**: en LANE, para *splits* o tres partes desde tres pistas MIDI.
- **PB Range**: rango del pitch bend global, 0–24 semitonos (2).
- **MPE**: activa *Lower* (canal maestro 1, notas en 2–16) o *Upper* (canal maestro 16, notas en 1–15). Cada nota recibe su propio bend (*MPE PB Range*, 0–96 semitonos, 48 por defecto), presión y slide (CC 74), disponibles como fuentes por nota. Con MPE se ignoran los canales de capa.

En REAPER, para MPE pon la pista en modo de entrada MIDI *All channels* y no fuerces un canal en el envío al plugin.

# Master {#master}

La cadena master procesa la suma final: **EQ → Saturador → Compresor → Width → Limitador → Output**.

![Página MASTER, pestaña CHAIN](img/master.jpg)

| Parámetro | Rango (defecto) | Qué hace |
| --- | --- | --- |
| Bypass Master Chain | On/Off (Off) | Salta EQ, saturador, compresor y width. Limitador y Output siguen activos. |
| Master EQ On y bandas | Igual que el EQ de capa | EQ de cinco bandas sobre la mezcla. |
| Analyzer | Off, Pre, Post, Pre+Post (Post) | Espectro antes y/o después del EQ, dibujado bajo la curva. |
| Sat On | On/Off (On) | Activa el saturador. |
| Sat Drive | 0–100 % (0) | Ganancia hacia la saturación, hasta ×21, con compensación. |
| Sat Mix | 0–100 % (100 %) | Mezcla seco/saturado (paralelo). |
| Sat Flavour | Trans, Tube (Trans) | *Trans*: curva simétrica firme, armónicos impares. *Tube*: curva con polarización, armónicos pares, más cálida. |
| Sat Oversampling | Off, x2, x4 (x2) | Sobremuestreo que reduce el aliasing de la saturación. |
| Comp On | On/Off (On) | Activa el compresor. Con Ratio 1:1 y Makeup 0 no hace nada. |
| Comp Thresh | −60 – 0 dB (0) | Umbral. Modulable. |
| Comp Ratio | 1:1 – 20:1 (1:1) | Relación. |
| Comp Attack / Release | 0,1–200 ms (10) / 10–2000 ms (150) | Tiempos. |
| Comp Knee | 0–24 dB (6) | Rodilla suave. |
| Comp Makeup | 0–24 dB (0) | Ganancia de compensación. |
| Comp Glue | 0–100 % (0) | Mezcla la detección de la entrada (*feed-forward*, preciso) con la de la salida (*feedback*, como los compresores de bus clásicos): más glue, compresión más suave y «pegada». |
| Comp SC HPF | 20–500 Hz (20) | Paso alto en el detector: los graves dejan de hacer bombear el compresor. |
| Comp Ext Sidechain | On/Off (Off) | El detector escucha la entrada de sidechain del plugin. Actívala y enruta audio a ella en el DAW. |
| Width On / Master Width | On / 0–2 (1) | Anchura M/S. |
| Master Bass Mono | 0–500 Hz (0 = off) | Graves en mono por debajo de esta frecuencia. |
| Limiter On | On/Off (Off) | Limitador con look-ahead de 1,5 ms y estimación de pico verdadero (*true peak*) entre muestras. |
| Limiter Ceiling | −12 – 0 dBTP (−1) | Techo. |
| Limiter Release | 1–1000 ms (100) | Liberación en modo Manual. |
| Limiter Release Mode | Manual, Auto (Auto) | *Auto*: de 30 ms a unos 630 ms según la reducción media; transparente en material denso. |
| Output Gain | −60 – +12 dB (0) | Volumen final. Modulable. |

**Latencia.** El plugin informa siempre de 1,5 ms de latencia (la del look-ahead), esté el limitador activo o no. Así el DAW compensa sin saltos al activarlo.

**Medidores.** Pico, pico verdadero, reducción de ganancia de compresor y limitador, y correlación estéreo (+1 mono, 0 decorrelado, −1 en contrafase).

**Visualizadores.** Cascada espectral, nube de fase, terreno y galaxia. Clic cambia de vista, la rueda hace zoom y el clic derecho cambia la paleta. Son solo visuales.

# Efectos {#fx}

![Efectos: buses de envío e INSERT](img/fxbuses.jpg)

MASTER → **FX** muestra cuatro cadenas en paralelo, cada una con tres ranuras que se procesan de arriba abajo:

- **Buses de envío A, B y C**, alimentados por los envíos de las capas. Un bus devuelve solo lo que sale de sus efectos (100 % húmedo), con su propio nivel **Return**. Por defecto el bus A tiene una Reverb y el B un Delay.
- **INSERT**, sobre toda la mezcla (capas y retornos de los buses) antes de la cadena master. Los efectos que solo producen señal húmeda (Reverb, Delay, Freq Shift, Howl) la suman aquí sobre la seca, así que una Reverb en INSERT funciona como en el Deluge.

Cada ranura tiene un tipo, un interruptor **On**, hasta seis parámetros y, según el tipo, un menú de **modo** y uno o dos interruptores. En el menú los tipos se agrupan en **Deluge** y **Caosmo**. Todos los parámetros de las ranuras se pueden modular desde la matriz, donde aparecen con su propio nombre (*FX A1 Room*, *FX I2 Threshold*…).

## Efectos del Deluge {#fx-deluge}

Catorce efectos del firmware comunitario del **Synthstrom Audible Deluge**, copiados de su repositorio abierto y compilados tal cual: la misma aritmética de coma fija de 32 bits, los mismos bloques de 64 muestras y las mismas tablas. Sus controles muestran los **valores de menú 0–50** del Deluge (±25 en los bipolares) y pasan por las conversiones del propio firmware. Con sus ajustes por defecto no cambian el nivel.

| Efecto | Parámetros | Modo e interruptores | Qué hace |
| --- | --- | --- | --- |
| Reverb | Room, Damp, Width, HPF, LPF, Level | Model: Freeverb, Mutable, Digital | *Freeverb*: el clásico de Jezar, denso y brillante. *Mutable*: de los módulos de Mutable Instruments, difusa y modulada. *Digital*: la propia del Deluge. |
| Delay | Rate, Amount, Level | Sync: Free, 2 bars … 1/64 (normal, T tresillo, D con puntillo); PING-PONG, ANALOG | El delay del Deluge. En Free, Rate fija el tiempo. Sincronizado, el tiempo sigue el tempo del host y Rate lo afina (25 = exacto). *Analog* añade saturación y la respuesta de un *bucket brigade*. |
| Grain | Size, Mix, Density, Pitch Rnd, Level | — | El granulador del Deluge. |
| Chorus, Stereo Chorus | Rate, Depth, Offset, Level | — | Chorus; el estéreo abre las voces. |
| Flanger | Rate, Feedback, Level | — | Flanger con realimentación. |
| Phaser | Rate, Depth, Feedback, Level | — | Phaser. |
| Warble | Rate, Depth, Feedback, Offset, Level | — | Chorus con movimiento irregular, de cinta. |
| Dimension | Rate, Depth, Offset, Level | — | Chorus estéreo inspirado en el Roland Dimension D. |
| Bass/Treble | Bass, Treble, Bass F, Treble F | — | EQ de estantes. |
| Lo-Fi | Decimate, Bitcrush | — | Reducción de frecuencia de muestreo (aliasing a propósito) y de resolución. |
| Saturation | Amount (0–15), Level | — | La saturación digital del Deluge. |
| Compressor | Threshold, Ratio, Attack, Release, SC HPF, Blend | — | El compresor master del Deluge: detección RMS con realimentación, muy musical bombeando. Blend es compresión en paralelo. La ranura muestra su reducción de ganancia. |
| Stutter | Rate, Level | Mode: Quantised, Free, Quantised Ping-Pong, Free Ping-Pong; HOLD, REVERSE | Mientras **HOLD** está activo (o salta un disparo con la acción *Stutter*) repite el fragmento que acaba de sonar. Rate fija la longitud al empezar. |

**Level.** En los efectos del Deluge que mezclan su salida, *Level* es la cantidad de señal húmeda (Chorus al 100 % suena como en el Deluge).

## Efectos de Caosmo {#fx-caosmo}

| Efecto | P1 | P2 | P3 | P4 | P5 |
| --- | --- | --- | --- | --- | --- |
| Freq Shift | Shift (±2 kHz) | FB | Level | — | — |
| Howl | Freq (40 Hz – 4 kHz) | FB (0–120 %) | Damp | Drive | Level |
| Ring Mod | Freq (1 Hz – 4 kHz) | Level | — | — | — |

- **Freq Shift**: desplazador de frecuencia por transformada de Hilbert. Mueve todas las frecuencias la misma cantidad (inarmónico). Con FB hace espirales que suben o bajan. Los desplazamientos hacia arriba se filtran antes, así que nada se pliega desde encima de la frecuencia de Nyquist.
- **Howl**: un retardo afinado en *Freq* con un pasabanda en la realimentación: acople de micrófono y altavoz. Por encima de un 70 % de FB (menos con Drive) puede autooscilar.
- **Ring Mod**: multiplica la señal por un seno, al doble de la frecuencia de muestreo: del trémolo (frecuencias bajas) a campanas inarmónicas.
- **Diffuse, Mag Noise, Rand Comb, Noise Synth, Wave Loss, Squiz**: ver *Efectos espectrales y de ciclo*. Su conmutador (Freeze, Stable, Regular) es el primer interruptor de la ranura.

**Truco.** Un disparo en modo *Clock* sincronizado con el host, con la acción *Stutter* y una longitud corta, abre todas las ranuras Stutter a tiempo: redobles automáticos.
