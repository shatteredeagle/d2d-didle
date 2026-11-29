// SPDX-License-Identifier: GPL-3.0-or-later
// test-links: rules d2s
// test-includes: apps/d2d/devctl
// The dry transmute (rules::cube_dry) and the devctl verb `cube make`
// (apps/d2d/devctl/cube_verbs.hpp): gem and rune upgrades answer their one
// output, deterministic; a random-roll row answers not deterministic and no
// item; the inputs stay as they were; the Cube-owned word is required.
#include <cube.hpp>
#include <cube_verbs.hpp>
#include <d2s_items.hpp>
#include <rules.hpp>

#include <cassert>
#include <cstdio>
#include <string>
#include <vector>

int main() {
    using namespace d2d::rules;
    Tables tables;
    tables.types["gem"] = { .always_normal = true };
    tables.types["rune"] = { .always_normal = true };
    tables.types["ring"] = {};
    for (const char* code : { "gcr", "gfr", "gsr", "glr", "gcb", "gfb", "gsb", "glb", "gcv", "gfv", "gsv", "glv" }) {
        tables.item_base[code] = { .cost = 1 };
        tables.item_info[code] = { .type = "gem" };
    }
    for (const char* code : { "r01", "r02" }) {
        tables.item_base[code] = { .cost = 1 };
        tables.item_info[code] = { .type = "rune" };
    }
    tables.item_base["rin"] = { .level = 1 };
    tables.item_info["rin"] = { .type = "ring" };

    auto row = [&](const char* in, const char* out, int count) {
        CubeRecipe recipe{ .enabled = true, .numinputs = count };
        recipe.inputs[0] = compile_cube_input(tables, std::string("\"") + in + ",qty=" + std::to_string(count) + "\"");
        recipe.outputs[0] = compile_cube_output(tables, out);
        return recipe;
    };
    CubeRecipe reroll{ .enabled = true, .numinputs = 2 };   // a ring and a gem: a new magic ring (a random roll)
    reroll.inputs[0] = compile_cube_input(tables, "rin");
    reroll.inputs[1] = compile_cube_input(tables, "gcr");
    reroll.outputs[0] = compile_cube_output(tables, "\"usetype,mag\"");
    const std::vector<CubeRecipe> recipes{ row("gcr", "gfr", 3), row("gfr", "gsr", 3), row("gsr", "glr", 3),
                                           row("gcb", "gfb", 3), row("gcv", "gfv", 3), row("r01", "r02", 3), reroll };

    auto dry = [&](const std::vector<d2d::d2s::Item>& items) {
        std::vector<const d2d::d2s::Item*> cube;
        for (const auto& item : items) cube.push_back(&item);
        return cube_dry(tables, recipes, cube, 30, 0, true, 1);
    };
    // The three gem upgrades of one kind, the chipped one of two more kinds, one rune upgrade.
    for (const auto& [in, out, want_row] : { std::tuple{ "gcr", "gfr", 0 }, { "gfr", "gsr", 1 }, { "gsr", "glr", 2 }, { "gcb", "gfb", 3 },
                                            { "gcv", "gfv", 4 }, { "r01", "r02", 5 } }) {
        const d2d::d2s::Item gem{ .code = in, .identified = true, .ilvl = 12 };
        const std::vector<d2d::d2s::Item> items(3, gem);
        const auto before = items;
        const auto made = dry(items);
        assert(made.row == want_row && made.deterministic && !made.portal);
        assert(made.items.size() == 1 && made.items[0].code == out && made.items[0].quality == 2 && made.items[0].props.empty());
        assert((made.consumed == std::vector<int>{ 0, 1, 2 }));
        for (std::size_t index = 0; index < items.size(); ++index) assert(cube_same_item(items[index], before[index]));
        assert(dry(items).items[0].code == out);   // the same answer again
    }
    // Two chipped rubies: no row (the count must match).
    assert(dry(std::vector<d2d::d2s::Item>(2, d2d::d2s::Item{ .code = "gcr" })).row < 0);
    // The random-roll row: found, not deterministic, no item made.
    {
        const std::vector<d2d::d2s::Item> items{ { .code = "rin", .ilvl = 20 }, { .code = "gcr", .ilvl = 5 } };
        const auto made = dry(items);
        assert(made.row == 6 && !made.deterministic && made.items.empty() && made.consumed.size() == 2);
    }

    // The verb on real bytes: gems written by the save writer, read back by the verb.
    d2d::d2s::ItemTables item_tables;
    item_tables.compact = { "gcr", "gfr", "gsr", "glr", "gcb", "gfb", "gcv", "gfv", "r01", "r02", "rin" };
    const auto hex_of = [&](const char* code) {
        return d2d::client::cube_verbs::write_hex(d2d::d2s::Item{ .code = code, .location = 0, .panel = 5, .identified = true, .simple = true }, item_tables);
    };
    const d2d::client::cube_verbs::Hero hero{ .in_game = true, .clvl = 30, .diff = 0, .cls = 1, .expansion = true };
    const auto run = [&](std::vector<std::string> args) {
        args.insert(args.begin(), { "cube", "make" });
        return d2d::client::cube_verbs::make(tables, recipes, item_tables, hero, args);
    };
    const std::string ruby = hex_of("gcr");
    const std::string answer = run({ "owned=1", ruby, ruby, ruby });
    std::printf("%s", answer.c_str());
    assert(answer.starts_with("cube row=0 det=1 n=1 consumed=0,1,2\n#0 raw="));
    assert(answer.find(" code=gfr q=2 ") != std::string::npos && answer.ends_with("ok\n"));
    assert(answer.find("norm=" + hex_of("gfr")) != std::string::npos);
    const std::string rune = hex_of("r01");
    assert(run({ "owned=1", rune, rune, rune }).find(" code=r02 ") != std::string::npos);
    assert(run({ "owned=0", ruby, ruby, ruby }).starts_with("err nocube"));
    assert(run({ ruby, ruby, ruby }).starts_with("err usage"));
    assert(run({ "owned=1", ruby, ruby }).starts_with("err norecipe"));
    assert(run({ "owned=1", "zz" + ruby.substr(2) }).starts_with("err parse"));
    assert(run({ "owned=1", ruby + "00" }).starts_with("err parse"));
    assert(run({ "owned=1", hex_of("rin"), ruby }) == "cube row=6 det=0 why=random consumed=0,1\nok\n");
    const d2d::client::cube_verbs::Hero away{};
    assert(d2d::client::cube_verbs::make(tables, recipes, item_tables, away, { "cube", "make", "owned=1", ruby, ruby, ruby }).starts_with("err nogame"));
    assert(d2d::client::cube_verbs::make(tables, recipes, item_tables, away, { "cube", "make", "owned=1", "clvl=9", "diff=0", ruby, ruby, ruby })
               .starts_with("cube row=0 det=1"));
    std::puts("test_cube_make: ok");
}
