/* ESP32-S3 loads executable words through the instruction bus. Keep byte
   constants after the last complete instruction word in the ELF address map. */
SECTIONS { .fold_text_end (READONLY) : { . = ALIGN(4); } } INSERT AFTER .text;
