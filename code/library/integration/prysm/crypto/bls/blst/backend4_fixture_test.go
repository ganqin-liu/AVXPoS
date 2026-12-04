//go:build linux && amd64 && !blst_disabled && !bazel

package blst

import (
	"encoding/binary"
	"testing"

	"github.com/OffchainLabs/prysm/v7/crypto/bls/common"
	blstlib "github.com/supranational/blst/bindings/go"
)

type backend4Fixture struct {
	keys    []common.PublicKey
	sigs    [][]byte
	msgs    [][32]byte
	same    []*blstlib.P2Affine
	message [32]byte
}

func makeBackend4Fixture(t testing.TB, n int) backend4Fixture {
	t.Helper()
	f := backend4Fixture{keys: make([]common.PublicKey, n), sigs: make([][]byte, n), msgs: make([][32]byte, n), same: make([]*blstlib.P2Affine, n)}
	f.message[0] = 0x69
	for i := 0; i < n; i++ {
		var raw [32]byte
		binary.BigEndian.PutUint64(raw[24:], uint64(i+1))
		sk, err := SecretKeyFromBytes(raw[:])
		if err != nil {
			t.Fatal(err)
		}
		f.keys[i] = sk.PublicKey()
		f.msgs[i][0] = 0x54
		binary.LittleEndian.PutUint64(f.msgs[i][8:], uint64(i))
		f.sigs[i] = sk.Sign(f.msgs[i][:]).Marshal()
		f.same[i] = sk.Sign(f.message[:]).(*Signature).s
	}
	return f
}
