// SPDX-License-Identifier: GPL-3.0-only
package oelf

import (
	"bytes"
	"debug/elf"
	"encoding/binary"
	"os"
	"path/filepath"
	"testing"
)

// Fixture ELF64 ordinaire : table de sections large, une section dynamique
// et une table de chaînes. Aucune signature, exécution ou console.
func dynamicFixture(t *testing.T, index int) (*OrbisElf, []byte, int) {
	t.Helper()
	const sections = 1530
	const shoff = 64
	const shentsize = 64
	const payload = shoff + sections*shentsize
	header := elf.Header64{
		Ident: [16]byte{0x7f, 'E', 'L', 'F', 2, 1, 1},
		Type:  uint16(elf.ET_DYN), Machine: uint16(elf.EM_X86_64), Version: 1,
		Ehsize: 64, Shoff: shoff, Shentsize: shentsize, Shnum: sections,
	}
	var buf bytes.Buffer
	if err := binary.Write(&buf, binary.LittleEndian, header); err != nil {
		t.Fatal(err)
	}
	for i := 0; i < sections; i++ {
		sh := elf.Section64{}
		if i > 0 {
			sh.Type = uint32(elf.SHT_PROGBITS)
			sh.Off = payload
		}
		if i == 1 {
			sh.Type = uint32(elf.SHT_STRTAB)
			sh.Off = payload
			sh.Size = 1
		}
		if i == index {
			sh.Type = uint32(elf.SHT_DYNAMIC)
			sh.Off = payload + 8
			sh.Addr = payload + 8
			sh.Size = 16
			sh.Link = 1
			sh.Addralign = 8
			sh.Entsize = 16
		}
		if err := binary.Write(&buf, binary.LittleEndian, sh); err != nil {
			t.Fatal(err)
		}
	}
	buf.Write(make([]byte, 24))
	input := filepath.Join(t.TempDir(), "input.elf")
	output := filepath.Join(t.TempDir(), "output.elf")
	original := buf.Bytes()
	if err := os.WriteFile(input, original, 0600); err != nil {
		t.Fatal(err)
	}
	if err := os.WriteFile(output, original, 0600); err != nil {
		t.Fatal(err)
	}
	parsed, err := elf.Open(input)
	if err != nil {
		t.Fatal(err)
	}
	t.Cleanup(func() { parsed.Close() })
	final, err := os.OpenFile(output, os.O_RDWR, 0600)
	if err != nil {
		t.Fatal(err)
	}
	t.Cleanup(func() { final.Close() })
	return &OrbisElf{ElfToConvertName: input, ElfToConvert: parsed, FinalFile: final}, original, shoff + index*shentsize
}

func TestRewriteDynamicSectionHeaderLargeTable(t *testing.T) {
	savedOff, savedSize := _offsetOfDynamic, _sizeOfDynamic
	t.Cleanup(func() { _offsetOfDynamic, _sizeOfDynamic = savedOff, savedSize })
	_offsetOfDynamic, _sizeOfDynamic = 120000, 32
	for _, index := range []int{10, 1023, 1024, 1434, 1524} {
		o, original, offset := dynamicFixture(t, index)
		if err := o.RewriteDynamicSectionHeader(); err != nil {
			t.Fatalf("index %d: %v", index, err)
		}
		got, err := os.ReadFile(o.FinalFile.Name())
		if err != nil {
			t.Fatal(err)
		}
		want := append([]byte(nil), original...)
		binary.LittleEndian.PutUint64(want[offset+16:offset+24], _offsetOfDynamic)
		binary.LittleEndian.PutUint64(want[offset+24:offset+32], _offsetOfDynamic)
		binary.LittleEndian.PutUint64(want[offset+32:offset+40], _sizeOfDynamic)
		if !bytes.Equal(got, want) {
			t.Fatalf("index %d: section incorrecte ou données tierces modifiées", index)
		}
		input, err := os.ReadFile(o.ElfToConvertName)
		if err != nil {
			t.Fatal(err)
		}
		if !bytes.Equal(input, original) {
			t.Fatal("entrée modifiée")
		}
	}
}

func TestRewriteDynamicSectionHeaderMissing(t *testing.T) {
	o, original, _ := dynamicFixture(t, -1)
	if err := o.RewriteDynamicSectionHeader(); err == nil {
		t.Fatal("section absente acceptée")
	}
	got, err := os.ReadFile(o.FinalFile.Name())
	if err != nil {
		t.Fatal(err)
	}
	if !bytes.Equal(got, original) {
		t.Fatal("sortie modifiée malgré absence")
	}
}
