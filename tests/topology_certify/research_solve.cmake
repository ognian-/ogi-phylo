trial(2 certify --source first.pb --release --out release-missing)
trial(2 certify --source first.pb --depth-sweeps 2 --release --release --out release-twice)
trial(2 certify --source first.pb --depth-sweeps 4 --release --operands --out release-conflict)
trial(3 certify --source first.pb --depth-sweeps 4 --release --out released
      --seconds 20 --work 2000000000 --verify-work 500000000)
string(JSON releases GET "${response}" discovery portfolios release_calls)
trial(0 verify --certificate released)
