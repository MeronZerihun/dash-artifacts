python get_section_addresses.py ciphertexts $1 > elf_location.txt
python get_section_addresses.py plaintexts $1 > plaintext_elf_location.txt
../../../pin -t obj-intel64/taint_global_ciphertexts.so -- $1 > out/$2.out 2> out/$2.taints





 
