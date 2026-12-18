// Export an ordered subset of one historical batch, including all earlier
// primitives and cuts. Read no payment, residual or price feature here.
// Both the native refit and the offline audit check all reconstructed rows.
#include "benchmark-r13-forecast-data.hpp"

using namespace std;
using namespace partner;

string pairs(View s, int cut_limit = -1) {
  if (s == "-")
    return "0";
  auto items = split(s, ',');
  string result = to_string(items.size());
  for (auto item : items) {
    auto key = pop(item, ':');
    if (cut_limit >= 0) {
      check(key.starts_with("p"), "nonprimitive cut premise");
      key.remove_prefix(1);
      check(num<unsigned>(key) < unsigned(cut_limit), "new cut dependency");
    }
    check(!key.empty() && !item.empty(), "empty pair");
    result += " ";
    result += key;
    result += " ";
    result += item;
  }
  return result;
}

int main(int argc, char **argv) try {
  check(argc == 6, "usage: export HISTORY FRAME SELECTION NEW_BANK NEW_MAP");
  const auto frame = num<int>(argv[2]);
  check(frame >= 1, "frame must introduce new primitives");
  string line;
  set<string> selected;
  ifstream choices(argv[3]);
  while (getline(choices, line))
    check(line.starts_with("p") && selected.insert(line).second,
          "invalid or repeated ID");
  check(choices.eof() && !selected.empty(), "no selected IDs");
  ifstream history(argv[1]);
  vector<string> primitives, cuts, primitive_labels, cut_labels, sources;
  int initial = -1, sites = 0, columns = 0, base = 0, np = 0, ng = 0, seen = -1;
  int first = -1, expected_cuts = -1;
  bool end = false;
  while (getline(history, line)) {
    if (!line.starts_with("R\t") && !line.starts_with("F\t") &&
        !line.starts_with("H\t") && !line.starts_with("P\t") &&
        !line.starts_with("E\t"))
      continue;
    auto t = split(line, '\t');
    check(!end, "data after end");
    if (t[0] == "H") {
      check(t.size() == 9 && t[1] == "1" && t[2] == "full" && t[8] == "1" && !sites,
            "expected one full trajectory");
      sites = num(t[5]);
      base = num(t[7]);
    } else if (t[0] == "P") {
      check(t.size() == 6 && t[1] == "0" && sites > 0 && !columns, "partition");
      columns = num(t[3]);
      initial = num(t[4]);
      expected_cuts = num(t[5]);
    } else if (t[0] == "F") {
      check(t.size() == 11 && num(t[1]) == ++seen && t[5] == "1" && t[6] == "0" &&
                t[10] == "1" && ng == expected_cuts && (seen || np == initial),
            "invalid frame");
      if (seen == frame)
        first = np;
    } else if (t[0] == "R") {
      check(t.size() == 11 && t[2] == "0" && num(t[1]) == seen && columns >= sites,
            "invalid row timing");
      if (seen > frame)
        continue;
      const bool cut = t[4] == "14";
      check(t[3] == (cut ? "g" + to_string(ng++) : "p" + to_string(np++)),
            "unstable row key");
      if (seen >= 0)
        check(seen > 0 && (t[4] == "3" || t[4] == "4"), "unsupported new row");
      if (seen == frame && !selected.erase(string(t[3])))
        continue;
      (cut ? cuts : primitives).push_back("R " + string(t[6]) + " " + string(t[7]) + " " +
                                          pairs(t[8]));
      if (cut) {
        cut_labels.push_back("K " + string(t[5]) + " " + pairs(t[9], initial));
      } else {
        primitive_labels.push_back("P " + string(t[4]) + " " + string(t[5]) + " " +
                                   pairs(t[10]));
        if (seen == frame)
          sources.emplace_back(t[3]);
      }
    } else {
      end = t[0] == "E" && t.size() == 2 && num(t[1]) == seen + 1;
    }
  }
  check(history.eof() && end && seen >= frame && first > 0 &&
            selected.empty() && primitives.size() == first + sources.size(),
        "unknown input, skipped row, or selected ID outside requested frame");
  ofstream out(argv[4]), table(argv[5]);
  out.exceptions(ios::badbit | ios::failbit);
  table.exceptions(ios::badbit | ios::failbit);
  out << "BANK1 " << sites << ' ' << columns << ' ' << base << ' ' << primitives.size()
      << ' ' << cuts.size() << '\n';
  for (auto *v : {&primitives, &cuts, &primitive_labels, &cut_labels})
    for (auto &row : *v)
      out << row << '\n';
  table << "current\toriginal\n";
  for (size_t j = 0; j < sources.size(); ++j)
    table << "p" << first+j << '\t' << sources[j] << '\n';
  out.close();
  table.close();
  cout << first << '\t' << ng << '\t' << sources.size() << '\t' << np-first << '\n';
} catch (const exception &e) {
  cerr << e.what() << '\n';
  return 1;
}
