// bcn-p2p escrow helper (see bcn-p2p/SPEC.md). Licensed under the GNU Lesser General Public License.
// Stateless key math for 2-of-3 (or 2-of-2) escrow on an Amethyst address. Every command prints one JSON object.

#include <iostream>
#include <vector>
#include "Core/Config.hpp"
#include "Core/Currency.hpp"
#include "common/CommandLine.hpp"
#include "common/StringTools.hpp"
#include "crypto/crypto.hpp"
#include "crypto/crypto_helpers.hpp"

using namespace cn;
using namespace common;
using namespace crypto;

static const char USAGE[] = R"(bcn-escrow - bcn-p2p escrow key tool (TEST VERSION, not reviewed by a cryptographer)

Shares (each pair X,Y of parties derives k_XY by Diffie-Hellman; escrow spend secret s = sum of all k_XY):
  bcn-escrow keygen                                   long-term trade key {secret, public}
  bcn-escrow share <trade_id> <my_secret> <peer_pub>  {share k_XY, commitment k_XY*H}
  bcn-escrow sum-secrets <k1> [<k2> ...]              {secret s, sH}
  bcn-escrow sum-points <P1> [<P2> ...]               {point} (sH from share commitments)
  bcn-escrow address <main|test|stage> <view_seed> <sH>   {address} first Amethyst address of the escrow
  bcn-escrow new-view-seed                            {view_seed}

Joint proof that sH = s*H, s split as s = x_1 + x_2 + ... (each party proves its x_i):
  bcn-escrow proof-nonce                              {k (keep secret), R = k*H, commit = keccak(R)}
  bcn-escrow proof-check-commit <R> <commit>          {valid}
  bcn-escrow proof-challenge <sH> <R1> [<R2> ...]     {c = Hs(sH || R1+R2+...)}
  bcn-escrow proof-respond <c> <k> <x>                {r = k - c*x}
  bcn-escrow proof-combine <sH> <c> <r1> [<r2> ...]   {proof, valid}

walletd import lines (walletd --create-wallet --wallet-type=escrow --import-keys):
  bcn-escrow import-full <view_seed> <s>              {import}  128 hex
  bcn-escrow import-view <view_seed> <sH> <proof>     {import}  256 hex
)";

[[noreturn]] static void fail(const std::string &msg) {
	std::cout << "{\"error\": \"" << msg << "\"}" << std::endl;
	exit(1);
}

template<typename T>
static T from(const std::string &hex, const char *what) {
	T v;
	if (!pod_from_hex(hex, &v))
		fail(std::string("bad hex for ") + what);
	return v;
}
static SecretKey scalar(const std::string &hex, const char *what) {
	SecretKey s = from<SecretKey>(hex, what);
	if (!sc_isvalid_vartime(&s))
		fail(std::string("not a reduced scalar: ") + what);
	return s;
}
static PublicKey point(const std::string &hex, const char *what) {
	PublicKey p = from<PublicKey>(hex, what);
	if (!key_in_main_subgroup(p))
		fail(std::string("point not in main subgroup: ") + what);
	return p;
}
static PublicKey mul_H(const SecretKey &s) { return to_bytes(H * s); }
template<typename T>
static std::string hx(const T &v) { return pod_to_hex(v); }

int main(int argc, const char *argv[]) {
	std::vector<std::string> a(argv + 1, argv + argc);
	if (a.empty() || a[0] == "-h" || a[0] == "--help") {
		std::cout << USAGE;
		return a.empty() ? 1 : 0;
	}
	const std::string &cmd = a[0];
	auto need              = [&](size_t n) {
        if (a.size() < n + 1)
            fail("not enough arguments for " + cmd);
	};
	if (cmd == "keygen") {
		KeyPair kp = random_keypair();
		std::cout << "{\"secret\": \"" << hx(kp.secret_key) << "\", \"public\": \"" << hx(kp.public_key) << "\"}" << std::endl;
	} else if (cmd == "new-view-seed") {
		Hash h;
		generate_random_bytes(h.data, sizeof(h.data));
		std::cout << "{\"view_seed\": \"" << hx(h) << "\"}" << std::endl;
	} else if (cmd == "share") {
		need(3);
		BinaryArray trade_id;
		if (!from_hex(a[1], &trade_id) || trade_id.size() < 16)
			fail("trade_id must be at least 16 bytes of hex");
		const SecretKey my  = scalar(a[2], "my_secret");
		const PublicKey peer = point(a[3], "peer_pub");
		const PublicKey dh   = to_bytes(P3(peer) * my);
		KeccakStream ks;
		ks.append("bcn-p2p-escrow-share-v1");
		ks.append(trade_id.data(), trade_id.size());
		ks.append(dh);
		const SecretKey k = ks.hash_to_scalar();
		std::cout << "{\"share\": \"" << hx(k) << "\", \"commitment\": \"" << hx(mul_H(k)) << "\"}" << std::endl;
	} else if (cmd == "sum-secrets") {
		need(1);
		SecretKey s{};
		for (size_t i = 1; i < a.size(); ++i)
			s = s + scalar(a[i], "share");
		std::cout << "{\"secret\": \"" << hx(s) << "\", \"sH\": \"" << hx(mul_H(s)) << "\"}" << std::endl;
	} else if (cmd == "sum-points") {
		need(1);
		P3 sum(point(a[1], "point"));
		for (size_t i = 2; i < a.size(); ++i)
			sum = sum + P3(point(a[i], "point"));
		std::cout << "{\"point\": \"" << hx(to_bytes(sum)) << "\"}" << std::endl;
	} else if (cmd == "address") {
		need(3);
		const std::string net = "--net=" + a[1];
		const char *cargv[]   = {"bcn-escrow", net.c_str()};
		CommandLine cl(2, cargv);
		Config config(cl);
		Currency currency(config);
		const Hash view_seed     = from<Hash>(a[2], "view_seed");
		const PublicKey sH       = point(a[3], "sH");
		const BinaryArray vk     = view_seed.as_binary_array() | as_binary_array("view_key");
		const SecretKey v        = hash_to_scalar(vk.data(), vk.size());
		const BinaryArray ak     = view_seed.as_binary_array() | as_binary_array("view_key_audit");
		const SecretKey a0       = hash_to_scalar(ak.data(), ak.size());
		const PublicKey A_plus_sH = to_bytes(P3(a0 * G) + P3(sH));
		std::vector<KeyPair> keys(1);
		generate_hd_spendkeys(SecretKey{}, A_plus_sH, 0, &keys);
		const PublicKey S  = keys.at(0).public_key;
		const PublicKey Sv = to_bytes(P3(S) * v);
		std::cout << "{\"address\": \"" << currency.account_address_as_string(AccountAddressAmethyst{S, Sv}) << "\"}"
		          << std::endl;
	} else if (cmd == "proof-nonce") {
		const SecretKey k = random_scalar();
		const PublicKey R = mul_H(k);
		std::cout << "{\"k\": \"" << hx(k) << "\", \"R\": \"" << hx(R) << "\", \"commit\": \"" << hx(cn_fast_hash(R.data, sizeof(R.data)))
		          << "\"}" << std::endl;
	} else if (cmd == "proof-check-commit") {
		need(2);
		const PublicKey R = point(a[1], "R");
		const bool ok     = cn_fast_hash(R.data, sizeof(R.data)) == from<Hash>(a[2], "commit");
		std::cout << "{\"valid\": " << (ok ? "true" : "false") << "}" << std::endl;
	} else if (cmd == "proof-challenge") {
		need(2);
		const PublicKey sH = point(a[1], "sH");
		P3 R(point(a[2], "R"));
		for (size_t i = 3; i < a.size(); ++i)
			R = R + P3(point(a[i], "R"));
		KeccakStream ks;  // must match crypto::check_proof_H
		ks.append(sH);
		ks.append(to_bytes(R));
		std::cout << "{\"c\": \"" << hx(ks.hash_to_scalar()) << "\"}" << std::endl;
	} else if (cmd == "proof-respond") {
		need(3);
		const SecretKey c = scalar(a[1], "c");
		const SecretKey k = scalar(a[2], "k");
		const SecretKey x = scalar(a[3], "x");
		const SecretKey r = k - c * x;
		std::cout << "{\"r\": \"" << hx(r) << "\"}" << std::endl;
	} else if (cmd == "proof-combine") {
		need(3);
		const PublicKey sH = point(a[1], "sH");
		Signature sig;
		sig.c = scalar(a[2], "c");
		SecretKey r{};
		for (size_t i = 3; i < a.size(); ++i)
			r = r + scalar(a[i], "r");
		sig.r         = r;
		const bool ok = check_proof_H(sH, sig);
		std::cout << "{\"proof\": \"" << pod_to_hex(sig.c) << pod_to_hex(sig.r) << "\", \"valid\": "
		          << (ok ? "true" : "false") << "}" << std::endl;
		return ok ? 0 : 1;
	} else if (cmd == "import-full") {
		need(2);
		const Hash vs     = from<Hash>(a[1], "view_seed");
		const SecretKey s = scalar(a[2], "s");
		std::cout << "{\"import\": \"" << hx(vs) << hx(s) << "\"}" << std::endl;
	} else if (cmd == "import-view") {
		need(3);
		const Hash vs      = from<Hash>(a[1], "view_seed");
		const PublicKey sH = point(a[2], "sH");
		if (a[3].size() != 128)
			fail("proof must be 128 hex");
		Signature sig;
		sig.c = scalar(a[3].substr(0, 64), "proof.c");
		sig.r = scalar(a[3].substr(64), "proof.r");
		if (!check_proof_H(sH, sig))
			fail("proof does not verify");
		std::cout << "{\"import\": \"" << hx(vs) << hx(sH) << a[3] << "\"}" << std::endl;
	} else {
		fail("unknown command " + cmd + ", see --help");
	}
	return 0;
}
