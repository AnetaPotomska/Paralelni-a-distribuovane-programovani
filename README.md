# Úloha MHR: minimální hranový řez souvislého grafu

## Vstupní data:

- **n** = přirozené číslo představující počet uzlů grafu **G**, _10 =< n < 100_
- **k** = přirozené číslo představující průměrný stupeň uzlu grafu **G**, _5 =< k < n_
- **G(V,E)** = jednoduchý souvislý neorientovaný hranově ohodnocený graf o **n** uzlech a průměrném stupni **k**, váhy hran jsou z intervalu <71,149>
- **a** = přirozené číslo, _5 =< a =< n/2_

## Úkol:

Nalezněte rozklad množiny uzlů **V** do dvou disjunktních podmnožin **X** a **Y** tak, aby:

- **|X| = a** a **|Y| = n-a** nebo obráceně
- součet ohodnocení všech hran **{u,v}** takových, že **u** je z **X** a **v** je z **Y** (čili *váha hranového řezu mezi* **X** a **Y**), je *minimální*.

## Výstup algoritmu:

Výpis všech hranových řezů s minimální vahou: výpis podmnožin uzlů **X** a **Y**, výpis počtu hran řezu mezi **X** a **Y** a výpis váhy tohoto řezu.

## Sekvenční algoritmus:

- Řešení existuje vždy, vždy existuje hranový řez mezi množinami rozkladu **X** a **Y**. Hranových řezů s minimální vahou může být více.
- Sekvenční algoritmus je typu [BB-DFS](xref:prohledavani-do-hloubky#bb-dfs) s hloubkou prohledávaného prostoru **a**.
- **Přípustný mezistav** je vytvoření disjunktních podmnožin **X** a **Y** takových, že **min(|X|,|Y|) =< a** a **|X|+|Y| =< n**.
- **Cena**, kterou minimalizujeme, je součet vah hran řezu mezi **X** a **Y**.
- **Přípustný koncový stav** je rozklad množiny uzlů **V** do dvou disjunktních podmnožin velikosti **a** a **n-a**.

## Doporučení pro sekvenční algoritmus:

- Postupujeme tak, že postupně přiřazujeme uzlům grafu příznak 0 nebo 1. Příznak 0 znamená, že uzel patří do **X** a příznak 1, že uzel patří do **Y**.
- Průběžně počítáme váhu řezu pro již přiřazené uzly a pokud je tato váha větší než dosud nalezené minimum, tuto větev ukončíme.
- Stejně tak ukončíme větev, pokud velikost menší podmnožiny uzlů překročí **a**.
- Větev ukončíme, i pokud v daném mezistavu zjistíme pomocí dolního odhadu váhy zbývajícího řezu, že z tohoto mezistavu nelze žádným způsobem vytvořit přípustný koncový stav s menší vahou řezu, než je nejlepší dosud nalezené řešení (čili toto prořezávání lze dělat až po té, kdy vypočteme váhu prvního řezu).
- **Dolní odhad váhy zbývajícího řezu** lze spočítat tak, že pro každý zatím nepřiřazený uzel grafu v daném mezistavu s částečným řezem vypočteme, o kolik by se váha řezu zvýšila, pokud by uzel patřil do **X**, o kolik by se zvýšila, pokud by tento uzel patřil do **Y** a vezmeme menší z těchto dvou hodnot a tato minima posčítáme pro všechny nepřiřazené uzly.

## Paralelní algoritmus:

Paralelní algoritmus je typu [Master-Slave](xref:prohledavani-do-hloubky#master-slave).

## Testovací grafy graf_n_k.txt s referenčními časy a řešeními:

| Soubor          | Hodnota **a** | Sekvenční čas [s] | # volání rek. fce | Min. váha řezu | # řešení |
|-----------------|---------------|-------------------|-------------------|----------------|----------|
| graf_10_5.txt   | 5             | 0,0               | 218               | 974            | 1        |
| graf_10_6b.txt  | 5             | 0,0               | 305               | 1300           | 4        |
| graf_10_7.txt   | 5             | 0,0               | 308               | 1593           | 1        |
| graf_15_14.txt  | 5             | 0,0               | 9K                | 4963           | 2        |
| graf_20_7.txt   | 7             | 0,02              | 34K               | 2110           | 1        |
| graf_20_7.txt   | 10            | 0,02              | 43K               | 2378           | 1        |
| graf_20_12.txt  | 10            | 0,02              | 142K              | 5060           | 1        |
| graf_20_17.txt  | 10            | 0,02              | 235K              | 7995           | 1        |
| graf_30_10.txt  | 10            | 1,9               | 9M                | 4636           | 1        |
| graf_30_10.txt  | 15            | 3.9               | 17M               | 5333           | 1        |
| graf_30_20.txt  | 15            | 13                | 59M               | 13159          | 1        |
| graf_32_22.txt  | 10            | 6.3               | 66M               | 13707          | 1        |
| graf_32_25.txt  | 12            | 24                | 268M              | 18114          | 1        |
| graf_35_25.txt  | 12            | 65                | 662M              | 18711          | 1        |
| graf_35_25.txt  | 17            | 191               | 2.1G              | 21163          | 1        |
| graf_40_8.txt   | 15            | 180               | 828M              | 4256           | 1        |
| graf_40_8.txt   | 20            | 275               | 1.1G              | 4690           | 1        |
| graf_40_15.txt  | 15            | 403               | 4.1G              | 10098          | 1        |
| graf_40_15.txt  | 20            | 2312              | 10.9G             | 11361          | 1        |
| graf_40_25.txt  | 20            | 5052              | 26.6G             | 21697          | 1        |

- Pokud vám uvedené testovací grafy ([DOWNLOAD](link:{imagesdir}/down/graf_mhr.zip)) nevyhovují (např. dosažené časy jsou nevhodné pro závěřečnou zprávu), použijte [generátor](xref:Generator-neorientovanych-grafu#generátor) grafů s volbou typu grafu "*-t AD -n PU -k PS -w71,149*", který vygeneruje souvislý neorientovaný neohodnocený graf o **PU** uzlech a průměrném stupni **PS** a následně hrany ohodnotí číselnými *vahami* z intervalu _<71,149>_.