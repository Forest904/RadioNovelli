# USB e hub

## Topologia conosciuta

microSD J7 -> USB2244 U3 -> USB2514B U13 porta downstream 4 ->
`2184200.usb/ci_hdrc.1/usb2/2-1/2-1.4`. Hub osservato `0424:2514`;
reader `0424:2240`. LTE usa U19 downstream 3; lettore ottico J8 tramite
Initio `13fd:1140`. Le porte esterne esistono nel progetto ma non hanno una
qualifica universale per dispositivi arbitrari.

## Baseline live e diagnosi

ram12 dimostra inserimento microSD, lettura RO e rimozione controller nel
cleanup; ram11l dimostra lettore ottico, TOC/CD-DA ed eject. Queste sono le
baseline USB reali disponibili, non una qualifica LTE o adattatori Ethernet.
Ripartire da identita/topologia sysfs e alimentazione/reset prima del filesystem
o del decoder. Non assumere `/dev/sda` immutabile; non spegnere hub condivisi
mentre un altro servizio usa una porta. La 3V3 J7 resta presente fino allo
spegnimento, anche dopo cleanup software USB.

## Procedure e fonti

Dettagli elettrici, sequenze, artefatti e catture sono mantenuti nei proprietari
[microSD](microsd.md), [lettore ottico](optical.md), [LTE](cellular.md).
Sorgenti `tools/ram-test-6.18/storage-media/` e `common/`; lo stato degli altri
client va verificato prima di applicare il cleanup della baseline isolata.
