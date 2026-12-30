#include "flzip_user_root_snapshot.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

namespace snap = flitzzip::clean_user_root_snapshot;
namespace {
using snap::Byte;
using snap::Index;
using snap::Outcome;
using snap::Status;
using snap::Token;
enum class Event {
    open,
    mark_first,
    mark_repeat,
    mark_final,
    seek,
    hash_begin,
    read,
    hash_update,
    hash_finish,
    hash_retire,
    absence,
    close
};
struct Trace {
    Event op{};
    Index i{snap::no_node};
    unsigned pass{};
    std::size_t at{}, n{};
    bool eof{};
    bool operator==(const Trace&) const = default;
};
struct PlanRow {
    std::string_view path;
    Index parent;
    unsigned depth;
    snap::Kind kind;
    snap::Access access;
};
struct Fixture {
    std::string_view id, source, destination;
    std::span<const std::string_view> files;
    std::span<const PlanRow> nodes;
    std::span<const Index> order;
    std::span<const std::size_t> extents;
    std::span<const std::string_view> digests;
    std::span<const Index> selected;
    Index source_index, destination_index;
    std::size_t absolute, relative_directories, normal, total;
};
constexpr std::array<std::string_view, 2U> p0_files{"docs/note.txt", "a"};
constexpr std::array<PlanRow, 6U> p0_nodes{
    {{"Q:\\", snap::no_node, 0U, snap::Kind::drive, snap::Access::ancestor},
     {"Q:\\Input", 0U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"Q:\\Output", 0U, 1U, snap::Kind::directory, snap::Access::destination_directory},
     {"a", 1U, 1U, snap::Kind::regular, snap::Access::source_file},
     {"docs", 1U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"docs/note.txt", 4U, 2U, snap::Kind::regular, snap::Access::source_file}}};
constexpr std::array<snap::Index, 2U> p0_order{3U, 5U};
constexpr std::array<std::size_t, 2U> p0_extents{0U, 4097U};
constexpr std::array<std::string_view, 2U> p0_digests{
    "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855",
    "63a883657e26cc09cc14d9210d9862ed5b09eeb34f2cbec816eb42dbb0a9c7eb"};
constexpr std::array<snap::Index, 5U> p0_selected{0U, 1U, 3U, 4U, 5U};

constexpr std::array<std::string_view, 3U> p1_files{"z", "a/d", "a/b/c"};
constexpr std::array<PlanRow, 10U> p1_nodes{
    {{"Q:\\", snap::no_node, 0U, snap::Kind::drive, snap::Access::ancestor},
     {"Q:\\A", 0U, 1U, snap::Kind::directory, snap::Access::ancestor},
     {"Q:\\A\\Alpha", 1U, 2U, snap::Kind::directory, snap::Access::ancestor},
     {"Q:\\A\\Zulu", 1U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"Q:\\A\\Alpha\\B", 2U, 3U, snap::Kind::directory, snap::Access::destination_directory},
     {"a", 3U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"z", 3U, 1U, snap::Kind::regular, snap::Access::source_file},
     {"a/b", 5U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"a/d", 5U, 2U, snap::Kind::regular, snap::Access::source_file},
     {"a/b/c", 7U, 3U, snap::Kind::regular, snap::Access::source_file}}};
constexpr std::array<snap::Index, 3U> p1_order{9U, 8U, 6U};
constexpr std::array<std::size_t, 3U> p1_extents{1U, 4096U, 65536U};
constexpr std::array<std::string_view, 3U> p1_digests{
    "6e340b9cffb37a989ca544e6bb780a2c78901d3fb33738768511a30617afa01d",
    "be51802bdd0428430cb9dcde93f15cb9ab339487187731fe7c7c2d1351ab91e5",
    "bf60b419f790b924b078abcf02acf2def0a64071b4f278d16b3d3a84bb25d1aa"};
constexpr std::array<snap::Index, 8U> p1_selected{0U, 1U, 3U, 5U, 6U, 7U, 8U, 9U};

constexpr std::array<std::string_view, 3U> p2_files{"r/b", "one", "r/a"};
constexpr std::array<PlanRow, 9U> p2_nodes{
    {{"Q:\\", snap::no_node, 0U, snap::Kind::drive, snap::Access::ancestor},
     {"Q:\\Alpha", 0U, 1U, snap::Kind::directory, snap::Access::destination_directory},
     {"Q:\\Zulu", 0U, 1U, snap::Kind::directory, snap::Access::ancestor},
     {"Q:\\Zulu\\Inner", 2U, 2U, snap::Kind::directory, snap::Access::ancestor},
     {"Q:\\Zulu\\Inner\\Source", 3U, 3U, snap::Kind::directory, snap::Access::source_directory},
     {"one", 4U, 1U, snap::Kind::regular, snap::Access::source_file},
     {"r", 4U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"r/a", 6U, 2U, snap::Kind::regular, snap::Access::source_file},
     {"r/b", 6U, 2U, snap::Kind::regular, snap::Access::source_file}}};
constexpr std::array<snap::Index, 3U> p2_order{5U, 7U, 8U};
constexpr std::array<std::size_t, 3U> p2_extents{1U, 4096U, 65536U};
constexpr std::array<std::string_view, 3U> p2_digests{
    "6e340b9cffb37a989ca544e6bb780a2c78901d3fb33738768511a30617afa01d",
    "be51802bdd0428430cb9dcde93f15cb9ab339487187731fe7c7c2d1351ab91e5",
    "bf60b419f790b924b078abcf02acf2def0a64071b4f278d16b3d3a84bb25d1aa"};
constexpr std::array<snap::Index, 8U> p2_selected{0U, 2U, 3U, 4U, 5U, 6U, 7U, 8U};

constexpr std::array<std::string_view, 3U> p3_files{"a", "d/c", "d/b"};
constexpr std::array<PlanRow, 9U> p3_nodes{
    {{"Q:\\", snap::no_node, 0U, snap::Kind::drive, snap::Access::ancestor},
     {"Q:\\A", 0U, 1U, snap::Kind::directory, snap::Access::ancestor},
     {"Q:\\Z", 0U, 1U, snap::Kind::directory, snap::Access::ancestor},
     {"Q:\\A\\Source", 1U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"Q:\\Z\\Output", 2U, 2U, snap::Kind::directory, snap::Access::destination_directory},
     {"a", 3U, 1U, snap::Kind::regular, snap::Access::source_file},
     {"d", 3U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"d/b", 6U, 2U, snap::Kind::regular, snap::Access::source_file},
     {"d/c", 6U, 2U, snap::Kind::regular, snap::Access::source_file}}};
constexpr std::array<snap::Index, 3U> p3_order{5U, 7U, 8U};
constexpr std::array<std::size_t, 3U> p3_extents{4095U, 4096U, 4097U};
constexpr std::array<std::string_view, 3U> p3_digests{
    "a524e545629dfb1235fb2dac1d8ca0dd3b59c725ffdd13b59f4e658ff841ca18",
    "be51802bdd0428430cb9dcde93f15cb9ab339487187731fe7c7c2d1351ab91e5",
    "ca0f084c084799d344cbec042c0c1d83cc29aa58e0f27a0cbe8d564331dfd7bf"};
constexpr std::array<snap::Index, 7U> p3_selected{0U, 1U, 3U, 5U, 6U, 7U, 8U};

constexpr std::array<std::string_view, 3U> p4_files{"z", "a", "b/c"};
constexpr std::array<PlanRow, 22U> p4_nodes{
    {{"Q:\\", snap::no_node, 0U, snap::Kind::drive, snap::Access::ancestor},
     {"Q:\\D00", 0U, 1U, snap::Kind::directory, snap::Access::ancestor},
     {"Q:\\D00\\D01", 1U, 2U, snap::Kind::directory, snap::Access::ancestor},
     {"Q:\\D00\\D01\\D02", 2U, 3U, snap::Kind::directory, snap::Access::ancestor},
     {"Q:\\D00\\D01\\D02\\D03", 3U, 4U, snap::Kind::directory, snap::Access::ancestor},
     {"Q:\\D00\\D01\\D02\\D03\\D04", 4U, 5U, snap::Kind::directory, snap::Access::ancestor},
     {"Q:\\D00\\D01\\D02\\D03\\D04\\D05", 5U, 6U, snap::Kind::directory, snap::Access::ancestor},
     {"Q:\\D00\\D01\\D02\\D03\\D04\\D05\\D06", 6U, 7U, snap::Kind::directory, snap::Access::ancestor},
     {"Q:\\D00\\D01\\D02\\D03\\D04\\D05\\D06\\D07", 7U, 8U, snap::Kind::directory, snap::Access::ancestor},
     {"Q:\\D00\\D01\\D02\\D03\\D04\\D05\\D06\\D07\\D08", 8U, 9U, snap::Kind::directory, snap::Access::ancestor},
     {"Q:\\D00\\D01\\D02\\D03\\D04\\D05\\D06\\D07\\D08\\D09", 9U, 10U, snap::Kind::directory, snap::Access::ancestor},
     {"Q:\\D00\\D01\\D02\\D03\\D04\\D05\\D06\\D07\\D08\\D09\\D10", 10U, 11U, snap::Kind::directory,
      snap::Access::ancestor},
     {"Q:\\D00\\D01\\D02\\D03\\D04\\D05\\D06\\D07\\D08\\D09\\D10\\D11", 11U, 12U, snap::Kind::directory,
      snap::Access::ancestor},
     {"Q:\\D00\\D01\\D02\\D03\\D04\\D05\\D06\\D07\\D08\\D09\\D10\\D11\\D12", 12U, 13U, snap::Kind::directory,
      snap::Access::ancestor},
     {"Q:\\D00\\D01\\D02\\D03\\D04\\D05\\D06\\D07\\D08\\D09\\D10\\D11\\D12\\D13", 13U, 14U, snap::Kind::directory,
      snap::Access::ancestor},
     {"Q:\\D00\\D01\\D02\\D03\\D04\\D05\\D06\\D07\\D08\\D09\\D10\\D11\\D12\\D13\\D14", 14U, 15U, snap::Kind::directory,
      snap::Access::ancestor},
     {"Q:\\D00\\D01\\D02\\D03\\D04\\D05\\D06\\D07\\D08\\D09\\D10\\D11\\D12\\D13\\D14\\S", 15U, 16U,
      snap::Kind::directory, snap::Access::source_directory},
     {"Q:\\D00\\D01\\D02\\D03\\D04\\D05\\D06\\D07\\D08\\D09\\D10\\D11\\D12\\D13\\D14\\T", 15U, 16U,
      snap::Kind::directory, snap::Access::destination_directory},
     {"a", 16U, 1U, snap::Kind::regular, snap::Access::source_file},
     {"b", 16U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"z", 16U, 1U, snap::Kind::regular, snap::Access::source_file},
     {"b/c", 19U, 2U, snap::Kind::regular, snap::Access::source_file}}};
constexpr std::array<snap::Index, 3U> p4_order{18U, 21U, 20U};
constexpr std::array<std::size_t, 3U> p4_extents{0U, 1U, 63U};
constexpr std::array<std::string_view, 3U> p4_digests{
    "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855",
    "4a64a107f0cb32536e5bce6c98c393db21cca7f4ea187ba8c4dca8b51d4ea80a",
    "0c221d32e2117241bb10e64d35c18fbb4e51e5266e3ed94bf04117423db67e7f"};
constexpr std::array<snap::Index, 21U> p4_selected{0U,  1U,  2U,  3U,  4U,  5U,  6U,  7U,  8U,  9U, 10U,
                                                   11U, 12U, 13U, 14U, 15U, 16U, 18U, 19U, 20U, 21U};

constexpr std::array<std::string_view, 1U> p5_files{"a"};
constexpr std::array<PlanRow, 3U> p5_nodes{
    {{"Q:\\", snap::no_node, 0U, snap::Kind::drive, snap::Access::ancestor},
     {"Q:\\Input", 0U, 1U, snap::Kind::directory, snap::Access::source_and_destination},
     {"a", 1U, 1U, snap::Kind::regular, snap::Access::source_file}}};
constexpr std::array<snap::Index, 1U> p5_order{2U};
constexpr std::array<std::size_t, 1U> p5_extents{0U};
constexpr std::array<std::string_view, 1U> p5_digests{
    "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"};
constexpr std::array<snap::Index, 0U> p5_selected{};

constexpr std::array<std::string_view, 64U> p6_files{
    "r00/d1/d2/d3/d4/d5/d6/leaf", "r01/d1/d2/d3/d4/d5/d6/leaf", "r02/d1/d2/d3/d4/d5/d6/leaf",
    "r03/d1/d2/d3/d4/d5/d6/leaf", "r04/d1/d2/d3/d4/d5/d6/leaf", "r05/d1/d2/d3/d4/d5/d6/leaf",
    "r06/d1/d2/d3/d4/d5/d6/leaf", "r07/d1/d2/d3/d4/d5/d6/leaf", "r08/d1/d2/d3/d4/d5/d6/leaf",
    "r09/d1/d2/d3/d4/d5/d6/leaf", "r10/d1/d2/d3/d4/d5/d6/leaf", "r11/d1/d2/d3/d4/d5/d6/leaf",
    "r12/d1/d2/d3/d4/d5/d6/leaf", "r13/d1/d2/d3/d4/d5/d6/leaf", "r14/d1/d2/d3/d4/d5/d6/leaf",
    "r15/d1/d2/d3/d4/d5/d6/leaf", "r16/d1/d2/d3/d4/d5/d6/leaf", "r17/d1/d2/d3/d4/d5/d6/leaf",
    "r18/d1/d2/d3/d4/d5/d6/leaf", "r19/d1/d2/d3/d4/d5/d6/leaf", "r20/d1/d2/d3/d4/d5/d6/leaf",
    "r21/d1/d2/d3/d4/d5/d6/leaf", "r22/d1/d2/d3/d4/d5/d6/leaf", "r23/d1/d2/d3/d4/d5/d6/leaf",
    "r24/d1/d2/d3/d4/d5/d6/leaf", "r25/d1/d2/d3/d4/d5/d6/leaf", "r26/d1/d2/d3/d4/d5/d6/leaf",
    "r27/d1/d2/d3/d4/d5/d6/leaf", "r28/d1/d2/d3/d4/d5/d6/leaf", "r29/d1/d2/d3/d4/d5/d6/leaf",
    "r30/d1/d2/d3/d4/d5/d6/leaf", "r31/d1/d2/d3/d4/d5/d6/leaf", "r32/d1/d2/d3/d4/d5/d6/leaf",
    "r33/d1/d2/d3/d4/d5/d6/leaf", "r34/d1/d2/d3/d4/d5/d6/leaf", "r35/d1/d2/d3/d4/d5/d6/leaf",
    "r36/d1/d2/d3/d4/d5/d6/leaf", "r37/d1/d2/d3/d4/d5/d6/leaf", "r38/d1/d2/d3/d4/d5/d6/leaf",
    "r39/d1/d2/d3/d4/d5/d6/leaf", "r40/d1/d2/d3/d4/d5/d6/leaf", "r41/d1/d2/d3/d4/d5/d6/leaf",
    "r42/d1/d2/d3/d4/d5/d6/leaf", "r43/d1/d2/d3/d4/d5/d6/leaf", "r44/d1/d2/d3/d4/d5/d6/leaf",
    "r45/d1/d2/d3/d4/d5/d6/leaf", "r46/d1/d2/d3/d4/d5/d6/leaf", "r47/d1/d2/d3/d4/d5/d6/leaf",
    "r48/d1/d2/d3/d4/d5/d6/leaf", "r49/d1/d2/d3/d4/d5/d6/leaf", "r50/d1/d2/d3/d4/d5/d6/leaf",
    "r51/d1/d2/d3/d4/d5/d6/leaf", "r52/d1/d2/d3/d4/d5/d6/leaf", "r53/d1/d2/d3/d4/d5/d6/leaf",
    "r54/d1/d2/d3/d4/d5/d6/leaf", "r55/d1/d2/d3/d4/d5/d6/leaf", "r56/d1/d2/d3/d4/d5/d6/leaf",
    "r57/d1/d2/d3/d4/d5/d6/leaf", "r58/d1/d2/d3/d4/d5/d6/leaf", "r59/d1/d2/d3/d4/d5/d6/leaf",
    "r60/d1/d2/d3/d4/d5/d6/leaf", "r61/d1/d2/d3/d4/d5/d6/leaf", "r62/d1/d2/d3/d4/d5/d6/leaf",
    "r63/d1/d2/d3/d4/d5/d6/leaf"};
constexpr std::array<PlanRow, 545U> p6_nodes{
    {{"Q:\\", snap::no_node, 0U, snap::Kind::drive, snap::Access::ancestor},
     {"Q:\\S00", 0U, 1U, snap::Kind::directory, snap::Access::ancestor},
     {"Q:\\T00", 0U, 1U, snap::Kind::directory, snap::Access::ancestor},
     {"Q:\\S00\\S01", 1U, 2U, snap::Kind::directory, snap::Access::ancestor},
     {"Q:\\T00\\T01", 2U, 2U, snap::Kind::directory, snap::Access::ancestor},
     {"Q:\\S00\\S01\\S02", 3U, 3U, snap::Kind::directory, snap::Access::ancestor},
     {"Q:\\T00\\T01\\T02", 4U, 3U, snap::Kind::directory, snap::Access::ancestor},
     {"Q:\\S00\\S01\\S02\\S03", 5U, 4U, snap::Kind::directory, snap::Access::ancestor},
     {"Q:\\T00\\T01\\T02\\T03", 6U, 4U, snap::Kind::directory, snap::Access::ancestor},
     {"Q:\\S00\\S01\\S02\\S03\\S04", 7U, 5U, snap::Kind::directory, snap::Access::ancestor},
     {"Q:\\T00\\T01\\T02\\T03\\T04", 8U, 5U, snap::Kind::directory, snap::Access::ancestor},
     {"Q:\\S00\\S01\\S02\\S03\\S04\\S05", 9U, 6U, snap::Kind::directory, snap::Access::ancestor},
     {"Q:\\T00\\T01\\T02\\T03\\T04\\T05", 10U, 6U, snap::Kind::directory, snap::Access::ancestor},
     {"Q:\\S00\\S01\\S02\\S03\\S04\\S05\\S06", 11U, 7U, snap::Kind::directory, snap::Access::ancestor},
     {"Q:\\T00\\T01\\T02\\T03\\T04\\T05\\T06", 12U, 7U, snap::Kind::directory, snap::Access::ancestor},
     {"Q:\\S00\\S01\\S02\\S03\\S04\\S05\\S06\\S07", 13U, 8U, snap::Kind::directory, snap::Access::ancestor},
     {"Q:\\T00\\T01\\T02\\T03\\T04\\T05\\T06\\T07", 14U, 8U, snap::Kind::directory, snap::Access::ancestor},
     {"Q:\\S00\\S01\\S02\\S03\\S04\\S05\\S06\\S07\\S08", 15U, 9U, snap::Kind::directory, snap::Access::ancestor},
     {"Q:\\T00\\T01\\T02\\T03\\T04\\T05\\T06\\T07\\T08", 16U, 9U, snap::Kind::directory, snap::Access::ancestor},
     {"Q:\\S00\\S01\\S02\\S03\\S04\\S05\\S06\\S07\\S08\\S09", 17U, 10U, snap::Kind::directory, snap::Access::ancestor},
     {"Q:\\T00\\T01\\T02\\T03\\T04\\T05\\T06\\T07\\T08\\T09", 18U, 10U, snap::Kind::directory, snap::Access::ancestor},
     {"Q:\\S00\\S01\\S02\\S03\\S04\\S05\\S06\\S07\\S08\\S09\\S10", 19U, 11U, snap::Kind::directory,
      snap::Access::ancestor},
     {"Q:\\T00\\T01\\T02\\T03\\T04\\T05\\T06\\T07\\T08\\T09\\T10", 20U, 11U, snap::Kind::directory,
      snap::Access::ancestor},
     {"Q:\\S00\\S01\\S02\\S03\\S04\\S05\\S06\\S07\\S08\\S09\\S10\\S11", 21U, 12U, snap::Kind::directory,
      snap::Access::ancestor},
     {"Q:\\T00\\T01\\T02\\T03\\T04\\T05\\T06\\T07\\T08\\T09\\T10\\T11", 22U, 12U, snap::Kind::directory,
      snap::Access::ancestor},
     {"Q:\\S00\\S01\\S02\\S03\\S04\\S05\\S06\\S07\\S08\\S09\\S10\\S11\\S12", 23U, 13U, snap::Kind::directory,
      snap::Access::ancestor},
     {"Q:\\T00\\T01\\T02\\T03\\T04\\T05\\T06\\T07\\T08\\T09\\T10\\T11\\T12", 24U, 13U, snap::Kind::directory,
      snap::Access::ancestor},
     {"Q:\\S00\\S01\\S02\\S03\\S04\\S05\\S06\\S07\\S08\\S09\\S10\\S11\\S12\\S13", 25U, 14U, snap::Kind::directory,
      snap::Access::ancestor},
     {"Q:\\T00\\T01\\T02\\T03\\T04\\T05\\T06\\T07\\T08\\T09\\T10\\T11\\T12\\T13", 26U, 14U, snap::Kind::directory,
      snap::Access::ancestor},
     {"Q:\\S00\\S01\\S02\\S03\\S04\\S05\\S06\\S07\\S08\\S09\\S10\\S11\\S12\\S13\\S14", 27U, 15U, snap::Kind::directory,
      snap::Access::ancestor},
     {"Q:\\T00\\T01\\T02\\T03\\T04\\T05\\T06\\T07\\T08\\T09\\T10\\T11\\T12\\T13\\T14", 28U, 15U, snap::Kind::directory,
      snap::Access::ancestor},
     {"Q:\\S00\\S01\\S02\\S03\\S04\\S05\\S06\\S07\\S08\\S09\\S10\\S11\\S12\\S13\\S14\\S15", 29U, 16U,
      snap::Kind::directory, snap::Access::source_directory},
     {"Q:\\T00\\T01\\T02\\T03\\T04\\T05\\T06\\T07\\T08\\T09\\T10\\T11\\T12\\T13\\T14\\T15", 30U, 16U,
      snap::Kind::directory, snap::Access::destination_directory},
     {"r00", 31U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"r01", 31U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"r02", 31U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"r03", 31U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"r04", 31U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"r05", 31U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"r06", 31U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"r07", 31U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"r08", 31U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"r09", 31U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"r10", 31U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"r11", 31U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"r12", 31U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"r13", 31U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"r14", 31U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"r15", 31U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"r16", 31U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"r17", 31U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"r18", 31U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"r19", 31U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"r20", 31U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"r21", 31U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"r22", 31U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"r23", 31U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"r24", 31U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"r25", 31U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"r26", 31U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"r27", 31U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"r28", 31U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"r29", 31U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"r30", 31U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"r31", 31U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"r32", 31U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"r33", 31U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"r34", 31U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"r35", 31U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"r36", 31U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"r37", 31U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"r38", 31U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"r39", 31U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"r40", 31U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"r41", 31U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"r42", 31U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"r43", 31U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"r44", 31U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"r45", 31U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"r46", 31U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"r47", 31U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"r48", 31U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"r49", 31U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"r50", 31U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"r51", 31U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"r52", 31U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"r53", 31U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"r54", 31U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"r55", 31U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"r56", 31U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"r57", 31U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"r58", 31U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"r59", 31U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"r60", 31U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"r61", 31U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"r62", 31U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"r63", 31U, 1U, snap::Kind::directory, snap::Access::source_directory},
     {"r00/d1", 33U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"r01/d1", 34U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"r02/d1", 35U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"r03/d1", 36U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"r04/d1", 37U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"r05/d1", 38U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"r06/d1", 39U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"r07/d1", 40U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"r08/d1", 41U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"r09/d1", 42U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"r10/d1", 43U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"r11/d1", 44U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"r12/d1", 45U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"r13/d1", 46U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"r14/d1", 47U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"r15/d1", 48U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"r16/d1", 49U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"r17/d1", 50U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"r18/d1", 51U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"r19/d1", 52U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"r20/d1", 53U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"r21/d1", 54U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"r22/d1", 55U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"r23/d1", 56U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"r24/d1", 57U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"r25/d1", 58U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"r26/d1", 59U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"r27/d1", 60U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"r28/d1", 61U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"r29/d1", 62U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"r30/d1", 63U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"r31/d1", 64U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"r32/d1", 65U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"r33/d1", 66U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"r34/d1", 67U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"r35/d1", 68U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"r36/d1", 69U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"r37/d1", 70U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"r38/d1", 71U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"r39/d1", 72U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"r40/d1", 73U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"r41/d1", 74U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"r42/d1", 75U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"r43/d1", 76U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"r44/d1", 77U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"r45/d1", 78U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"r46/d1", 79U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"r47/d1", 80U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"r48/d1", 81U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"r49/d1", 82U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"r50/d1", 83U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"r51/d1", 84U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"r52/d1", 85U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"r53/d1", 86U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"r54/d1", 87U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"r55/d1", 88U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"r56/d1", 89U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"r57/d1", 90U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"r58/d1", 91U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"r59/d1", 92U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"r60/d1", 93U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"r61/d1", 94U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"r62/d1", 95U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"r63/d1", 96U, 2U, snap::Kind::directory, snap::Access::source_directory},
     {"r00/d1/d2", 97U, 3U, snap::Kind::directory, snap::Access::source_directory},
     {"r01/d1/d2", 98U, 3U, snap::Kind::directory, snap::Access::source_directory},
     {"r02/d1/d2", 99U, 3U, snap::Kind::directory, snap::Access::source_directory},
     {"r03/d1/d2", 100U, 3U, snap::Kind::directory, snap::Access::source_directory},
     {"r04/d1/d2", 101U, 3U, snap::Kind::directory, snap::Access::source_directory},
     {"r05/d1/d2", 102U, 3U, snap::Kind::directory, snap::Access::source_directory},
     {"r06/d1/d2", 103U, 3U, snap::Kind::directory, snap::Access::source_directory},
     {"r07/d1/d2", 104U, 3U, snap::Kind::directory, snap::Access::source_directory},
     {"r08/d1/d2", 105U, 3U, snap::Kind::directory, snap::Access::source_directory},
     {"r09/d1/d2", 106U, 3U, snap::Kind::directory, snap::Access::source_directory},
     {"r10/d1/d2", 107U, 3U, snap::Kind::directory, snap::Access::source_directory},
     {"r11/d1/d2", 108U, 3U, snap::Kind::directory, snap::Access::source_directory},
     {"r12/d1/d2", 109U, 3U, snap::Kind::directory, snap::Access::source_directory},
     {"r13/d1/d2", 110U, 3U, snap::Kind::directory, snap::Access::source_directory},
     {"r14/d1/d2", 111U, 3U, snap::Kind::directory, snap::Access::source_directory},
     {"r15/d1/d2", 112U, 3U, snap::Kind::directory, snap::Access::source_directory},
     {"r16/d1/d2", 113U, 3U, snap::Kind::directory, snap::Access::source_directory},
     {"r17/d1/d2", 114U, 3U, snap::Kind::directory, snap::Access::source_directory},
     {"r18/d1/d2", 115U, 3U, snap::Kind::directory, snap::Access::source_directory},
     {"r19/d1/d2", 116U, 3U, snap::Kind::directory, snap::Access::source_directory},
     {"r20/d1/d2", 117U, 3U, snap::Kind::directory, snap::Access::source_directory},
     {"r21/d1/d2", 118U, 3U, snap::Kind::directory, snap::Access::source_directory},
     {"r22/d1/d2", 119U, 3U, snap::Kind::directory, snap::Access::source_directory},
     {"r23/d1/d2", 120U, 3U, snap::Kind::directory, snap::Access::source_directory},
     {"r24/d1/d2", 121U, 3U, snap::Kind::directory, snap::Access::source_directory},
     {"r25/d1/d2", 122U, 3U, snap::Kind::directory, snap::Access::source_directory},
     {"r26/d1/d2", 123U, 3U, snap::Kind::directory, snap::Access::source_directory},
     {"r27/d1/d2", 124U, 3U, snap::Kind::directory, snap::Access::source_directory},
     {"r28/d1/d2", 125U, 3U, snap::Kind::directory, snap::Access::source_directory},
     {"r29/d1/d2", 126U, 3U, snap::Kind::directory, snap::Access::source_directory},
     {"r30/d1/d2", 127U, 3U, snap::Kind::directory, snap::Access::source_directory},
     {"r31/d1/d2", 128U, 3U, snap::Kind::directory, snap::Access::source_directory},
     {"r32/d1/d2", 129U, 3U, snap::Kind::directory, snap::Access::source_directory},
     {"r33/d1/d2", 130U, 3U, snap::Kind::directory, snap::Access::source_directory},
     {"r34/d1/d2", 131U, 3U, snap::Kind::directory, snap::Access::source_directory},
     {"r35/d1/d2", 132U, 3U, snap::Kind::directory, snap::Access::source_directory},
     {"r36/d1/d2", 133U, 3U, snap::Kind::directory, snap::Access::source_directory},
     {"r37/d1/d2", 134U, 3U, snap::Kind::directory, snap::Access::source_directory},
     {"r38/d1/d2", 135U, 3U, snap::Kind::directory, snap::Access::source_directory},
     {"r39/d1/d2", 136U, 3U, snap::Kind::directory, snap::Access::source_directory},
     {"r40/d1/d2", 137U, 3U, snap::Kind::directory, snap::Access::source_directory},
     {"r41/d1/d2", 138U, 3U, snap::Kind::directory, snap::Access::source_directory},
     {"r42/d1/d2", 139U, 3U, snap::Kind::directory, snap::Access::source_directory},
     {"r43/d1/d2", 140U, 3U, snap::Kind::directory, snap::Access::source_directory},
     {"r44/d1/d2", 141U, 3U, snap::Kind::directory, snap::Access::source_directory},
     {"r45/d1/d2", 142U, 3U, snap::Kind::directory, snap::Access::source_directory},
     {"r46/d1/d2", 143U, 3U, snap::Kind::directory, snap::Access::source_directory},
     {"r47/d1/d2", 144U, 3U, snap::Kind::directory, snap::Access::source_directory},
     {"r48/d1/d2", 145U, 3U, snap::Kind::directory, snap::Access::source_directory},
     {"r49/d1/d2", 146U, 3U, snap::Kind::directory, snap::Access::source_directory},
     {"r50/d1/d2", 147U, 3U, snap::Kind::directory, snap::Access::source_directory},
     {"r51/d1/d2", 148U, 3U, snap::Kind::directory, snap::Access::source_directory},
     {"r52/d1/d2", 149U, 3U, snap::Kind::directory, snap::Access::source_directory},
     {"r53/d1/d2", 150U, 3U, snap::Kind::directory, snap::Access::source_directory},
     {"r54/d1/d2", 151U, 3U, snap::Kind::directory, snap::Access::source_directory},
     {"r55/d1/d2", 152U, 3U, snap::Kind::directory, snap::Access::source_directory},
     {"r56/d1/d2", 153U, 3U, snap::Kind::directory, snap::Access::source_directory},
     {"r57/d1/d2", 154U, 3U, snap::Kind::directory, snap::Access::source_directory},
     {"r58/d1/d2", 155U, 3U, snap::Kind::directory, snap::Access::source_directory},
     {"r59/d1/d2", 156U, 3U, snap::Kind::directory, snap::Access::source_directory},
     {"r60/d1/d2", 157U, 3U, snap::Kind::directory, snap::Access::source_directory},
     {"r61/d1/d2", 158U, 3U, snap::Kind::directory, snap::Access::source_directory},
     {"r62/d1/d2", 159U, 3U, snap::Kind::directory, snap::Access::source_directory},
     {"r63/d1/d2", 160U, 3U, snap::Kind::directory, snap::Access::source_directory},
     {"r00/d1/d2/d3", 161U, 4U, snap::Kind::directory, snap::Access::source_directory},
     {"r01/d1/d2/d3", 162U, 4U, snap::Kind::directory, snap::Access::source_directory},
     {"r02/d1/d2/d3", 163U, 4U, snap::Kind::directory, snap::Access::source_directory},
     {"r03/d1/d2/d3", 164U, 4U, snap::Kind::directory, snap::Access::source_directory},
     {"r04/d1/d2/d3", 165U, 4U, snap::Kind::directory, snap::Access::source_directory},
     {"r05/d1/d2/d3", 166U, 4U, snap::Kind::directory, snap::Access::source_directory},
     {"r06/d1/d2/d3", 167U, 4U, snap::Kind::directory, snap::Access::source_directory},
     {"r07/d1/d2/d3", 168U, 4U, snap::Kind::directory, snap::Access::source_directory},
     {"r08/d1/d2/d3", 169U, 4U, snap::Kind::directory, snap::Access::source_directory},
     {"r09/d1/d2/d3", 170U, 4U, snap::Kind::directory, snap::Access::source_directory},
     {"r10/d1/d2/d3", 171U, 4U, snap::Kind::directory, snap::Access::source_directory},
     {"r11/d1/d2/d3", 172U, 4U, snap::Kind::directory, snap::Access::source_directory},
     {"r12/d1/d2/d3", 173U, 4U, snap::Kind::directory, snap::Access::source_directory},
     {"r13/d1/d2/d3", 174U, 4U, snap::Kind::directory, snap::Access::source_directory},
     {"r14/d1/d2/d3", 175U, 4U, snap::Kind::directory, snap::Access::source_directory},
     {"r15/d1/d2/d3", 176U, 4U, snap::Kind::directory, snap::Access::source_directory},
     {"r16/d1/d2/d3", 177U, 4U, snap::Kind::directory, snap::Access::source_directory},
     {"r17/d1/d2/d3", 178U, 4U, snap::Kind::directory, snap::Access::source_directory},
     {"r18/d1/d2/d3", 179U, 4U, snap::Kind::directory, snap::Access::source_directory},
     {"r19/d1/d2/d3", 180U, 4U, snap::Kind::directory, snap::Access::source_directory},
     {"r20/d1/d2/d3", 181U, 4U, snap::Kind::directory, snap::Access::source_directory},
     {"r21/d1/d2/d3", 182U, 4U, snap::Kind::directory, snap::Access::source_directory},
     {"r22/d1/d2/d3", 183U, 4U, snap::Kind::directory, snap::Access::source_directory},
     {"r23/d1/d2/d3", 184U, 4U, snap::Kind::directory, snap::Access::source_directory},
     {"r24/d1/d2/d3", 185U, 4U, snap::Kind::directory, snap::Access::source_directory},
     {"r25/d1/d2/d3", 186U, 4U, snap::Kind::directory, snap::Access::source_directory},
     {"r26/d1/d2/d3", 187U, 4U, snap::Kind::directory, snap::Access::source_directory},
     {"r27/d1/d2/d3", 188U, 4U, snap::Kind::directory, snap::Access::source_directory},
     {"r28/d1/d2/d3", 189U, 4U, snap::Kind::directory, snap::Access::source_directory},
     {"r29/d1/d2/d3", 190U, 4U, snap::Kind::directory, snap::Access::source_directory},
     {"r30/d1/d2/d3", 191U, 4U, snap::Kind::directory, snap::Access::source_directory},
     {"r31/d1/d2/d3", 192U, 4U, snap::Kind::directory, snap::Access::source_directory},
     {"r32/d1/d2/d3", 193U, 4U, snap::Kind::directory, snap::Access::source_directory},
     {"r33/d1/d2/d3", 194U, 4U, snap::Kind::directory, snap::Access::source_directory},
     {"r34/d1/d2/d3", 195U, 4U, snap::Kind::directory, snap::Access::source_directory},
     {"r35/d1/d2/d3", 196U, 4U, snap::Kind::directory, snap::Access::source_directory},
     {"r36/d1/d2/d3", 197U, 4U, snap::Kind::directory, snap::Access::source_directory},
     {"r37/d1/d2/d3", 198U, 4U, snap::Kind::directory, snap::Access::source_directory},
     {"r38/d1/d2/d3", 199U, 4U, snap::Kind::directory, snap::Access::source_directory},
     {"r39/d1/d2/d3", 200U, 4U, snap::Kind::directory, snap::Access::source_directory},
     {"r40/d1/d2/d3", 201U, 4U, snap::Kind::directory, snap::Access::source_directory},
     {"r41/d1/d2/d3", 202U, 4U, snap::Kind::directory, snap::Access::source_directory},
     {"r42/d1/d2/d3", 203U, 4U, snap::Kind::directory, snap::Access::source_directory},
     {"r43/d1/d2/d3", 204U, 4U, snap::Kind::directory, snap::Access::source_directory},
     {"r44/d1/d2/d3", 205U, 4U, snap::Kind::directory, snap::Access::source_directory},
     {"r45/d1/d2/d3", 206U, 4U, snap::Kind::directory, snap::Access::source_directory},
     {"r46/d1/d2/d3", 207U, 4U, snap::Kind::directory, snap::Access::source_directory},
     {"r47/d1/d2/d3", 208U, 4U, snap::Kind::directory, snap::Access::source_directory},
     {"r48/d1/d2/d3", 209U, 4U, snap::Kind::directory, snap::Access::source_directory},
     {"r49/d1/d2/d3", 210U, 4U, snap::Kind::directory, snap::Access::source_directory},
     {"r50/d1/d2/d3", 211U, 4U, snap::Kind::directory, snap::Access::source_directory},
     {"r51/d1/d2/d3", 212U, 4U, snap::Kind::directory, snap::Access::source_directory},
     {"r52/d1/d2/d3", 213U, 4U, snap::Kind::directory, snap::Access::source_directory},
     {"r53/d1/d2/d3", 214U, 4U, snap::Kind::directory, snap::Access::source_directory},
     {"r54/d1/d2/d3", 215U, 4U, snap::Kind::directory, snap::Access::source_directory},
     {"r55/d1/d2/d3", 216U, 4U, snap::Kind::directory, snap::Access::source_directory},
     {"r56/d1/d2/d3", 217U, 4U, snap::Kind::directory, snap::Access::source_directory},
     {"r57/d1/d2/d3", 218U, 4U, snap::Kind::directory, snap::Access::source_directory},
     {"r58/d1/d2/d3", 219U, 4U, snap::Kind::directory, snap::Access::source_directory},
     {"r59/d1/d2/d3", 220U, 4U, snap::Kind::directory, snap::Access::source_directory},
     {"r60/d1/d2/d3", 221U, 4U, snap::Kind::directory, snap::Access::source_directory},
     {"r61/d1/d2/d3", 222U, 4U, snap::Kind::directory, snap::Access::source_directory},
     {"r62/d1/d2/d3", 223U, 4U, snap::Kind::directory, snap::Access::source_directory},
     {"r63/d1/d2/d3", 224U, 4U, snap::Kind::directory, snap::Access::source_directory},
     {"r00/d1/d2/d3/d4", 225U, 5U, snap::Kind::directory, snap::Access::source_directory},
     {"r01/d1/d2/d3/d4", 226U, 5U, snap::Kind::directory, snap::Access::source_directory},
     {"r02/d1/d2/d3/d4", 227U, 5U, snap::Kind::directory, snap::Access::source_directory},
     {"r03/d1/d2/d3/d4", 228U, 5U, snap::Kind::directory, snap::Access::source_directory},
     {"r04/d1/d2/d3/d4", 229U, 5U, snap::Kind::directory, snap::Access::source_directory},
     {"r05/d1/d2/d3/d4", 230U, 5U, snap::Kind::directory, snap::Access::source_directory},
     {"r06/d1/d2/d3/d4", 231U, 5U, snap::Kind::directory, snap::Access::source_directory},
     {"r07/d1/d2/d3/d4", 232U, 5U, snap::Kind::directory, snap::Access::source_directory},
     {"r08/d1/d2/d3/d4", 233U, 5U, snap::Kind::directory, snap::Access::source_directory},
     {"r09/d1/d2/d3/d4", 234U, 5U, snap::Kind::directory, snap::Access::source_directory},
     {"r10/d1/d2/d3/d4", 235U, 5U, snap::Kind::directory, snap::Access::source_directory},
     {"r11/d1/d2/d3/d4", 236U, 5U, snap::Kind::directory, snap::Access::source_directory},
     {"r12/d1/d2/d3/d4", 237U, 5U, snap::Kind::directory, snap::Access::source_directory},
     {"r13/d1/d2/d3/d4", 238U, 5U, snap::Kind::directory, snap::Access::source_directory},
     {"r14/d1/d2/d3/d4", 239U, 5U, snap::Kind::directory, snap::Access::source_directory},
     {"r15/d1/d2/d3/d4", 240U, 5U, snap::Kind::directory, snap::Access::source_directory},
     {"r16/d1/d2/d3/d4", 241U, 5U, snap::Kind::directory, snap::Access::source_directory},
     {"r17/d1/d2/d3/d4", 242U, 5U, snap::Kind::directory, snap::Access::source_directory},
     {"r18/d1/d2/d3/d4", 243U, 5U, snap::Kind::directory, snap::Access::source_directory},
     {"r19/d1/d2/d3/d4", 244U, 5U, snap::Kind::directory, snap::Access::source_directory},
     {"r20/d1/d2/d3/d4", 245U, 5U, snap::Kind::directory, snap::Access::source_directory},
     {"r21/d1/d2/d3/d4", 246U, 5U, snap::Kind::directory, snap::Access::source_directory},
     {"r22/d1/d2/d3/d4", 247U, 5U, snap::Kind::directory, snap::Access::source_directory},
     {"r23/d1/d2/d3/d4", 248U, 5U, snap::Kind::directory, snap::Access::source_directory},
     {"r24/d1/d2/d3/d4", 249U, 5U, snap::Kind::directory, snap::Access::source_directory},
     {"r25/d1/d2/d3/d4", 250U, 5U, snap::Kind::directory, snap::Access::source_directory},
     {"r26/d1/d2/d3/d4", 251U, 5U, snap::Kind::directory, snap::Access::source_directory},
     {"r27/d1/d2/d3/d4", 252U, 5U, snap::Kind::directory, snap::Access::source_directory},
     {"r28/d1/d2/d3/d4", 253U, 5U, snap::Kind::directory, snap::Access::source_directory},
     {"r29/d1/d2/d3/d4", 254U, 5U, snap::Kind::directory, snap::Access::source_directory},
     {"r30/d1/d2/d3/d4", 255U, 5U, snap::Kind::directory, snap::Access::source_directory},
     {"r31/d1/d2/d3/d4", 256U, 5U, snap::Kind::directory, snap::Access::source_directory},
     {"r32/d1/d2/d3/d4", 257U, 5U, snap::Kind::directory, snap::Access::source_directory},
     {"r33/d1/d2/d3/d4", 258U, 5U, snap::Kind::directory, snap::Access::source_directory},
     {"r34/d1/d2/d3/d4", 259U, 5U, snap::Kind::directory, snap::Access::source_directory},
     {"r35/d1/d2/d3/d4", 260U, 5U, snap::Kind::directory, snap::Access::source_directory},
     {"r36/d1/d2/d3/d4", 261U, 5U, snap::Kind::directory, snap::Access::source_directory},
     {"r37/d1/d2/d3/d4", 262U, 5U, snap::Kind::directory, snap::Access::source_directory},
     {"r38/d1/d2/d3/d4", 263U, 5U, snap::Kind::directory, snap::Access::source_directory},
     {"r39/d1/d2/d3/d4", 264U, 5U, snap::Kind::directory, snap::Access::source_directory},
     {"r40/d1/d2/d3/d4", 265U, 5U, snap::Kind::directory, snap::Access::source_directory},
     {"r41/d1/d2/d3/d4", 266U, 5U, snap::Kind::directory, snap::Access::source_directory},
     {"r42/d1/d2/d3/d4", 267U, 5U, snap::Kind::directory, snap::Access::source_directory},
     {"r43/d1/d2/d3/d4", 268U, 5U, snap::Kind::directory, snap::Access::source_directory},
     {"r44/d1/d2/d3/d4", 269U, 5U, snap::Kind::directory, snap::Access::source_directory},
     {"r45/d1/d2/d3/d4", 270U, 5U, snap::Kind::directory, snap::Access::source_directory},
     {"r46/d1/d2/d3/d4", 271U, 5U, snap::Kind::directory, snap::Access::source_directory},
     {"r47/d1/d2/d3/d4", 272U, 5U, snap::Kind::directory, snap::Access::source_directory},
     {"r48/d1/d2/d3/d4", 273U, 5U, snap::Kind::directory, snap::Access::source_directory},
     {"r49/d1/d2/d3/d4", 274U, 5U, snap::Kind::directory, snap::Access::source_directory},
     {"r50/d1/d2/d3/d4", 275U, 5U, snap::Kind::directory, snap::Access::source_directory},
     {"r51/d1/d2/d3/d4", 276U, 5U, snap::Kind::directory, snap::Access::source_directory},
     {"r52/d1/d2/d3/d4", 277U, 5U, snap::Kind::directory, snap::Access::source_directory},
     {"r53/d1/d2/d3/d4", 278U, 5U, snap::Kind::directory, snap::Access::source_directory},
     {"r54/d1/d2/d3/d4", 279U, 5U, snap::Kind::directory, snap::Access::source_directory},
     {"r55/d1/d2/d3/d4", 280U, 5U, snap::Kind::directory, snap::Access::source_directory},
     {"r56/d1/d2/d3/d4", 281U, 5U, snap::Kind::directory, snap::Access::source_directory},
     {"r57/d1/d2/d3/d4", 282U, 5U, snap::Kind::directory, snap::Access::source_directory},
     {"r58/d1/d2/d3/d4", 283U, 5U, snap::Kind::directory, snap::Access::source_directory},
     {"r59/d1/d2/d3/d4", 284U, 5U, snap::Kind::directory, snap::Access::source_directory},
     {"r60/d1/d2/d3/d4", 285U, 5U, snap::Kind::directory, snap::Access::source_directory},
     {"r61/d1/d2/d3/d4", 286U, 5U, snap::Kind::directory, snap::Access::source_directory},
     {"r62/d1/d2/d3/d4", 287U, 5U, snap::Kind::directory, snap::Access::source_directory},
     {"r63/d1/d2/d3/d4", 288U, 5U, snap::Kind::directory, snap::Access::source_directory},
     {"r00/d1/d2/d3/d4/d5", 289U, 6U, snap::Kind::directory, snap::Access::source_directory},
     {"r01/d1/d2/d3/d4/d5", 290U, 6U, snap::Kind::directory, snap::Access::source_directory},
     {"r02/d1/d2/d3/d4/d5", 291U, 6U, snap::Kind::directory, snap::Access::source_directory},
     {"r03/d1/d2/d3/d4/d5", 292U, 6U, snap::Kind::directory, snap::Access::source_directory},
     {"r04/d1/d2/d3/d4/d5", 293U, 6U, snap::Kind::directory, snap::Access::source_directory},
     {"r05/d1/d2/d3/d4/d5", 294U, 6U, snap::Kind::directory, snap::Access::source_directory},
     {"r06/d1/d2/d3/d4/d5", 295U, 6U, snap::Kind::directory, snap::Access::source_directory},
     {"r07/d1/d2/d3/d4/d5", 296U, 6U, snap::Kind::directory, snap::Access::source_directory},
     {"r08/d1/d2/d3/d4/d5", 297U, 6U, snap::Kind::directory, snap::Access::source_directory},
     {"r09/d1/d2/d3/d4/d5", 298U, 6U, snap::Kind::directory, snap::Access::source_directory},
     {"r10/d1/d2/d3/d4/d5", 299U, 6U, snap::Kind::directory, snap::Access::source_directory},
     {"r11/d1/d2/d3/d4/d5", 300U, 6U, snap::Kind::directory, snap::Access::source_directory},
     {"r12/d1/d2/d3/d4/d5", 301U, 6U, snap::Kind::directory, snap::Access::source_directory},
     {"r13/d1/d2/d3/d4/d5", 302U, 6U, snap::Kind::directory, snap::Access::source_directory},
     {"r14/d1/d2/d3/d4/d5", 303U, 6U, snap::Kind::directory, snap::Access::source_directory},
     {"r15/d1/d2/d3/d4/d5", 304U, 6U, snap::Kind::directory, snap::Access::source_directory},
     {"r16/d1/d2/d3/d4/d5", 305U, 6U, snap::Kind::directory, snap::Access::source_directory},
     {"r17/d1/d2/d3/d4/d5", 306U, 6U, snap::Kind::directory, snap::Access::source_directory},
     {"r18/d1/d2/d3/d4/d5", 307U, 6U, snap::Kind::directory, snap::Access::source_directory},
     {"r19/d1/d2/d3/d4/d5", 308U, 6U, snap::Kind::directory, snap::Access::source_directory},
     {"r20/d1/d2/d3/d4/d5", 309U, 6U, snap::Kind::directory, snap::Access::source_directory},
     {"r21/d1/d2/d3/d4/d5", 310U, 6U, snap::Kind::directory, snap::Access::source_directory},
     {"r22/d1/d2/d3/d4/d5", 311U, 6U, snap::Kind::directory, snap::Access::source_directory},
     {"r23/d1/d2/d3/d4/d5", 312U, 6U, snap::Kind::directory, snap::Access::source_directory},
     {"r24/d1/d2/d3/d4/d5", 313U, 6U, snap::Kind::directory, snap::Access::source_directory},
     {"r25/d1/d2/d3/d4/d5", 314U, 6U, snap::Kind::directory, snap::Access::source_directory},
     {"r26/d1/d2/d3/d4/d5", 315U, 6U, snap::Kind::directory, snap::Access::source_directory},
     {"r27/d1/d2/d3/d4/d5", 316U, 6U, snap::Kind::directory, snap::Access::source_directory},
     {"r28/d1/d2/d3/d4/d5", 317U, 6U, snap::Kind::directory, snap::Access::source_directory},
     {"r29/d1/d2/d3/d4/d5", 318U, 6U, snap::Kind::directory, snap::Access::source_directory},
     {"r30/d1/d2/d3/d4/d5", 319U, 6U, snap::Kind::directory, snap::Access::source_directory},
     {"r31/d1/d2/d3/d4/d5", 320U, 6U, snap::Kind::directory, snap::Access::source_directory},
     {"r32/d1/d2/d3/d4/d5", 321U, 6U, snap::Kind::directory, snap::Access::source_directory},
     {"r33/d1/d2/d3/d4/d5", 322U, 6U, snap::Kind::directory, snap::Access::source_directory},
     {"r34/d1/d2/d3/d4/d5", 323U, 6U, snap::Kind::directory, snap::Access::source_directory},
     {"r35/d1/d2/d3/d4/d5", 324U, 6U, snap::Kind::directory, snap::Access::source_directory},
     {"r36/d1/d2/d3/d4/d5", 325U, 6U, snap::Kind::directory, snap::Access::source_directory},
     {"r37/d1/d2/d3/d4/d5", 326U, 6U, snap::Kind::directory, snap::Access::source_directory},
     {"r38/d1/d2/d3/d4/d5", 327U, 6U, snap::Kind::directory, snap::Access::source_directory},
     {"r39/d1/d2/d3/d4/d5", 328U, 6U, snap::Kind::directory, snap::Access::source_directory},
     {"r40/d1/d2/d3/d4/d5", 329U, 6U, snap::Kind::directory, snap::Access::source_directory},
     {"r41/d1/d2/d3/d4/d5", 330U, 6U, snap::Kind::directory, snap::Access::source_directory},
     {"r42/d1/d2/d3/d4/d5", 331U, 6U, snap::Kind::directory, snap::Access::source_directory},
     {"r43/d1/d2/d3/d4/d5", 332U, 6U, snap::Kind::directory, snap::Access::source_directory},
     {"r44/d1/d2/d3/d4/d5", 333U, 6U, snap::Kind::directory, snap::Access::source_directory},
     {"r45/d1/d2/d3/d4/d5", 334U, 6U, snap::Kind::directory, snap::Access::source_directory},
     {"r46/d1/d2/d3/d4/d5", 335U, 6U, snap::Kind::directory, snap::Access::source_directory},
     {"r47/d1/d2/d3/d4/d5", 336U, 6U, snap::Kind::directory, snap::Access::source_directory},
     {"r48/d1/d2/d3/d4/d5", 337U, 6U, snap::Kind::directory, snap::Access::source_directory},
     {"r49/d1/d2/d3/d4/d5", 338U, 6U, snap::Kind::directory, snap::Access::source_directory},
     {"r50/d1/d2/d3/d4/d5", 339U, 6U, snap::Kind::directory, snap::Access::source_directory},
     {"r51/d1/d2/d3/d4/d5", 340U, 6U, snap::Kind::directory, snap::Access::source_directory},
     {"r52/d1/d2/d3/d4/d5", 341U, 6U, snap::Kind::directory, snap::Access::source_directory},
     {"r53/d1/d2/d3/d4/d5", 342U, 6U, snap::Kind::directory, snap::Access::source_directory},
     {"r54/d1/d2/d3/d4/d5", 343U, 6U, snap::Kind::directory, snap::Access::source_directory},
     {"r55/d1/d2/d3/d4/d5", 344U, 6U, snap::Kind::directory, snap::Access::source_directory},
     {"r56/d1/d2/d3/d4/d5", 345U, 6U, snap::Kind::directory, snap::Access::source_directory},
     {"r57/d1/d2/d3/d4/d5", 346U, 6U, snap::Kind::directory, snap::Access::source_directory},
     {"r58/d1/d2/d3/d4/d5", 347U, 6U, snap::Kind::directory, snap::Access::source_directory},
     {"r59/d1/d2/d3/d4/d5", 348U, 6U, snap::Kind::directory, snap::Access::source_directory},
     {"r60/d1/d2/d3/d4/d5", 349U, 6U, snap::Kind::directory, snap::Access::source_directory},
     {"r61/d1/d2/d3/d4/d5", 350U, 6U, snap::Kind::directory, snap::Access::source_directory},
     {"r62/d1/d2/d3/d4/d5", 351U, 6U, snap::Kind::directory, snap::Access::source_directory},
     {"r63/d1/d2/d3/d4/d5", 352U, 6U, snap::Kind::directory, snap::Access::source_directory},
     {"r00/d1/d2/d3/d4/d5/d6", 353U, 7U, snap::Kind::directory, snap::Access::source_directory},
     {"r01/d1/d2/d3/d4/d5/d6", 354U, 7U, snap::Kind::directory, snap::Access::source_directory},
     {"r02/d1/d2/d3/d4/d5/d6", 355U, 7U, snap::Kind::directory, snap::Access::source_directory},
     {"r03/d1/d2/d3/d4/d5/d6", 356U, 7U, snap::Kind::directory, snap::Access::source_directory},
     {"r04/d1/d2/d3/d4/d5/d6", 357U, 7U, snap::Kind::directory, snap::Access::source_directory},
     {"r05/d1/d2/d3/d4/d5/d6", 358U, 7U, snap::Kind::directory, snap::Access::source_directory},
     {"r06/d1/d2/d3/d4/d5/d6", 359U, 7U, snap::Kind::directory, snap::Access::source_directory},
     {"r07/d1/d2/d3/d4/d5/d6", 360U, 7U, snap::Kind::directory, snap::Access::source_directory},
     {"r08/d1/d2/d3/d4/d5/d6", 361U, 7U, snap::Kind::directory, snap::Access::source_directory},
     {"r09/d1/d2/d3/d4/d5/d6", 362U, 7U, snap::Kind::directory, snap::Access::source_directory},
     {"r10/d1/d2/d3/d4/d5/d6", 363U, 7U, snap::Kind::directory, snap::Access::source_directory},
     {"r11/d1/d2/d3/d4/d5/d6", 364U, 7U, snap::Kind::directory, snap::Access::source_directory},
     {"r12/d1/d2/d3/d4/d5/d6", 365U, 7U, snap::Kind::directory, snap::Access::source_directory},
     {"r13/d1/d2/d3/d4/d5/d6", 366U, 7U, snap::Kind::directory, snap::Access::source_directory},
     {"r14/d1/d2/d3/d4/d5/d6", 367U, 7U, snap::Kind::directory, snap::Access::source_directory},
     {"r15/d1/d2/d3/d4/d5/d6", 368U, 7U, snap::Kind::directory, snap::Access::source_directory},
     {"r16/d1/d2/d3/d4/d5/d6", 369U, 7U, snap::Kind::directory, snap::Access::source_directory},
     {"r17/d1/d2/d3/d4/d5/d6", 370U, 7U, snap::Kind::directory, snap::Access::source_directory},
     {"r18/d1/d2/d3/d4/d5/d6", 371U, 7U, snap::Kind::directory, snap::Access::source_directory},
     {"r19/d1/d2/d3/d4/d5/d6", 372U, 7U, snap::Kind::directory, snap::Access::source_directory},
     {"r20/d1/d2/d3/d4/d5/d6", 373U, 7U, snap::Kind::directory, snap::Access::source_directory},
     {"r21/d1/d2/d3/d4/d5/d6", 374U, 7U, snap::Kind::directory, snap::Access::source_directory},
     {"r22/d1/d2/d3/d4/d5/d6", 375U, 7U, snap::Kind::directory, snap::Access::source_directory},
     {"r23/d1/d2/d3/d4/d5/d6", 376U, 7U, snap::Kind::directory, snap::Access::source_directory},
     {"r24/d1/d2/d3/d4/d5/d6", 377U, 7U, snap::Kind::directory, snap::Access::source_directory},
     {"r25/d1/d2/d3/d4/d5/d6", 378U, 7U, snap::Kind::directory, snap::Access::source_directory},
     {"r26/d1/d2/d3/d4/d5/d6", 379U, 7U, snap::Kind::directory, snap::Access::source_directory},
     {"r27/d1/d2/d3/d4/d5/d6", 380U, 7U, snap::Kind::directory, snap::Access::source_directory},
     {"r28/d1/d2/d3/d4/d5/d6", 381U, 7U, snap::Kind::directory, snap::Access::source_directory},
     {"r29/d1/d2/d3/d4/d5/d6", 382U, 7U, snap::Kind::directory, snap::Access::source_directory},
     {"r30/d1/d2/d3/d4/d5/d6", 383U, 7U, snap::Kind::directory, snap::Access::source_directory},
     {"r31/d1/d2/d3/d4/d5/d6", 384U, 7U, snap::Kind::directory, snap::Access::source_directory},
     {"r32/d1/d2/d3/d4/d5/d6", 385U, 7U, snap::Kind::directory, snap::Access::source_directory},
     {"r33/d1/d2/d3/d4/d5/d6", 386U, 7U, snap::Kind::directory, snap::Access::source_directory},
     {"r34/d1/d2/d3/d4/d5/d6", 387U, 7U, snap::Kind::directory, snap::Access::source_directory},
     {"r35/d1/d2/d3/d4/d5/d6", 388U, 7U, snap::Kind::directory, snap::Access::source_directory},
     {"r36/d1/d2/d3/d4/d5/d6", 389U, 7U, snap::Kind::directory, snap::Access::source_directory},
     {"r37/d1/d2/d3/d4/d5/d6", 390U, 7U, snap::Kind::directory, snap::Access::source_directory},
     {"r38/d1/d2/d3/d4/d5/d6", 391U, 7U, snap::Kind::directory, snap::Access::source_directory},
     {"r39/d1/d2/d3/d4/d5/d6", 392U, 7U, snap::Kind::directory, snap::Access::source_directory},
     {"r40/d1/d2/d3/d4/d5/d6", 393U, 7U, snap::Kind::directory, snap::Access::source_directory},
     {"r41/d1/d2/d3/d4/d5/d6", 394U, 7U, snap::Kind::directory, snap::Access::source_directory},
     {"r42/d1/d2/d3/d4/d5/d6", 395U, 7U, snap::Kind::directory, snap::Access::source_directory},
     {"r43/d1/d2/d3/d4/d5/d6", 396U, 7U, snap::Kind::directory, snap::Access::source_directory},
     {"r44/d1/d2/d3/d4/d5/d6", 397U, 7U, snap::Kind::directory, snap::Access::source_directory},
     {"r45/d1/d2/d3/d4/d5/d6", 398U, 7U, snap::Kind::directory, snap::Access::source_directory},
     {"r46/d1/d2/d3/d4/d5/d6", 399U, 7U, snap::Kind::directory, snap::Access::source_directory},
     {"r47/d1/d2/d3/d4/d5/d6", 400U, 7U, snap::Kind::directory, snap::Access::source_directory},
     {"r48/d1/d2/d3/d4/d5/d6", 401U, 7U, snap::Kind::directory, snap::Access::source_directory},
     {"r49/d1/d2/d3/d4/d5/d6", 402U, 7U, snap::Kind::directory, snap::Access::source_directory},
     {"r50/d1/d2/d3/d4/d5/d6", 403U, 7U, snap::Kind::directory, snap::Access::source_directory},
     {"r51/d1/d2/d3/d4/d5/d6", 404U, 7U, snap::Kind::directory, snap::Access::source_directory},
     {"r52/d1/d2/d3/d4/d5/d6", 405U, 7U, snap::Kind::directory, snap::Access::source_directory},
     {"r53/d1/d2/d3/d4/d5/d6", 406U, 7U, snap::Kind::directory, snap::Access::source_directory},
     {"r54/d1/d2/d3/d4/d5/d6", 407U, 7U, snap::Kind::directory, snap::Access::source_directory},
     {"r55/d1/d2/d3/d4/d5/d6", 408U, 7U, snap::Kind::directory, snap::Access::source_directory},
     {"r56/d1/d2/d3/d4/d5/d6", 409U, 7U, snap::Kind::directory, snap::Access::source_directory},
     {"r57/d1/d2/d3/d4/d5/d6", 410U, 7U, snap::Kind::directory, snap::Access::source_directory},
     {"r58/d1/d2/d3/d4/d5/d6", 411U, 7U, snap::Kind::directory, snap::Access::source_directory},
     {"r59/d1/d2/d3/d4/d5/d6", 412U, 7U, snap::Kind::directory, snap::Access::source_directory},
     {"r60/d1/d2/d3/d4/d5/d6", 413U, 7U, snap::Kind::directory, snap::Access::source_directory},
     {"r61/d1/d2/d3/d4/d5/d6", 414U, 7U, snap::Kind::directory, snap::Access::source_directory},
     {"r62/d1/d2/d3/d4/d5/d6", 415U, 7U, snap::Kind::directory, snap::Access::source_directory},
     {"r63/d1/d2/d3/d4/d5/d6", 416U, 7U, snap::Kind::directory, snap::Access::source_directory},
     {"r00/d1/d2/d3/d4/d5/d6/leaf", 417U, 8U, snap::Kind::regular, snap::Access::source_file},
     {"r01/d1/d2/d3/d4/d5/d6/leaf", 418U, 8U, snap::Kind::regular, snap::Access::source_file},
     {"r02/d1/d2/d3/d4/d5/d6/leaf", 419U, 8U, snap::Kind::regular, snap::Access::source_file},
     {"r03/d1/d2/d3/d4/d5/d6/leaf", 420U, 8U, snap::Kind::regular, snap::Access::source_file},
     {"r04/d1/d2/d3/d4/d5/d6/leaf", 421U, 8U, snap::Kind::regular, snap::Access::source_file},
     {"r05/d1/d2/d3/d4/d5/d6/leaf", 422U, 8U, snap::Kind::regular, snap::Access::source_file},
     {"r06/d1/d2/d3/d4/d5/d6/leaf", 423U, 8U, snap::Kind::regular, snap::Access::source_file},
     {"r07/d1/d2/d3/d4/d5/d6/leaf", 424U, 8U, snap::Kind::regular, snap::Access::source_file},
     {"r08/d1/d2/d3/d4/d5/d6/leaf", 425U, 8U, snap::Kind::regular, snap::Access::source_file},
     {"r09/d1/d2/d3/d4/d5/d6/leaf", 426U, 8U, snap::Kind::regular, snap::Access::source_file},
     {"r10/d1/d2/d3/d4/d5/d6/leaf", 427U, 8U, snap::Kind::regular, snap::Access::source_file},
     {"r11/d1/d2/d3/d4/d5/d6/leaf", 428U, 8U, snap::Kind::regular, snap::Access::source_file},
     {"r12/d1/d2/d3/d4/d5/d6/leaf", 429U, 8U, snap::Kind::regular, snap::Access::source_file},
     {"r13/d1/d2/d3/d4/d5/d6/leaf", 430U, 8U, snap::Kind::regular, snap::Access::source_file},
     {"r14/d1/d2/d3/d4/d5/d6/leaf", 431U, 8U, snap::Kind::regular, snap::Access::source_file},
     {"r15/d1/d2/d3/d4/d5/d6/leaf", 432U, 8U, snap::Kind::regular, snap::Access::source_file},
     {"r16/d1/d2/d3/d4/d5/d6/leaf", 433U, 8U, snap::Kind::regular, snap::Access::source_file},
     {"r17/d1/d2/d3/d4/d5/d6/leaf", 434U, 8U, snap::Kind::regular, snap::Access::source_file},
     {"r18/d1/d2/d3/d4/d5/d6/leaf", 435U, 8U, snap::Kind::regular, snap::Access::source_file},
     {"r19/d1/d2/d3/d4/d5/d6/leaf", 436U, 8U, snap::Kind::regular, snap::Access::source_file},
     {"r20/d1/d2/d3/d4/d5/d6/leaf", 437U, 8U, snap::Kind::regular, snap::Access::source_file},
     {"r21/d1/d2/d3/d4/d5/d6/leaf", 438U, 8U, snap::Kind::regular, snap::Access::source_file},
     {"r22/d1/d2/d3/d4/d5/d6/leaf", 439U, 8U, snap::Kind::regular, snap::Access::source_file},
     {"r23/d1/d2/d3/d4/d5/d6/leaf", 440U, 8U, snap::Kind::regular, snap::Access::source_file},
     {"r24/d1/d2/d3/d4/d5/d6/leaf", 441U, 8U, snap::Kind::regular, snap::Access::source_file},
     {"r25/d1/d2/d3/d4/d5/d6/leaf", 442U, 8U, snap::Kind::regular, snap::Access::source_file},
     {"r26/d1/d2/d3/d4/d5/d6/leaf", 443U, 8U, snap::Kind::regular, snap::Access::source_file},
     {"r27/d1/d2/d3/d4/d5/d6/leaf", 444U, 8U, snap::Kind::regular, snap::Access::source_file},
     {"r28/d1/d2/d3/d4/d5/d6/leaf", 445U, 8U, snap::Kind::regular, snap::Access::source_file},
     {"r29/d1/d2/d3/d4/d5/d6/leaf", 446U, 8U, snap::Kind::regular, snap::Access::source_file},
     {"r30/d1/d2/d3/d4/d5/d6/leaf", 447U, 8U, snap::Kind::regular, snap::Access::source_file},
     {"r31/d1/d2/d3/d4/d5/d6/leaf", 448U, 8U, snap::Kind::regular, snap::Access::source_file},
     {"r32/d1/d2/d3/d4/d5/d6/leaf", 449U, 8U, snap::Kind::regular, snap::Access::source_file},
     {"r33/d1/d2/d3/d4/d5/d6/leaf", 450U, 8U, snap::Kind::regular, snap::Access::source_file},
     {"r34/d1/d2/d3/d4/d5/d6/leaf", 451U, 8U, snap::Kind::regular, snap::Access::source_file},
     {"r35/d1/d2/d3/d4/d5/d6/leaf", 452U, 8U, snap::Kind::regular, snap::Access::source_file},
     {"r36/d1/d2/d3/d4/d5/d6/leaf", 453U, 8U, snap::Kind::regular, snap::Access::source_file},
     {"r37/d1/d2/d3/d4/d5/d6/leaf", 454U, 8U, snap::Kind::regular, snap::Access::source_file},
     {"r38/d1/d2/d3/d4/d5/d6/leaf", 455U, 8U, snap::Kind::regular, snap::Access::source_file},
     {"r39/d1/d2/d3/d4/d5/d6/leaf", 456U, 8U, snap::Kind::regular, snap::Access::source_file},
     {"r40/d1/d2/d3/d4/d5/d6/leaf", 457U, 8U, snap::Kind::regular, snap::Access::source_file},
     {"r41/d1/d2/d3/d4/d5/d6/leaf", 458U, 8U, snap::Kind::regular, snap::Access::source_file},
     {"r42/d1/d2/d3/d4/d5/d6/leaf", 459U, 8U, snap::Kind::regular, snap::Access::source_file},
     {"r43/d1/d2/d3/d4/d5/d6/leaf", 460U, 8U, snap::Kind::regular, snap::Access::source_file},
     {"r44/d1/d2/d3/d4/d5/d6/leaf", 461U, 8U, snap::Kind::regular, snap::Access::source_file},
     {"r45/d1/d2/d3/d4/d5/d6/leaf", 462U, 8U, snap::Kind::regular, snap::Access::source_file},
     {"r46/d1/d2/d3/d4/d5/d6/leaf", 463U, 8U, snap::Kind::regular, snap::Access::source_file},
     {"r47/d1/d2/d3/d4/d5/d6/leaf", 464U, 8U, snap::Kind::regular, snap::Access::source_file},
     {"r48/d1/d2/d3/d4/d5/d6/leaf", 465U, 8U, snap::Kind::regular, snap::Access::source_file},
     {"r49/d1/d2/d3/d4/d5/d6/leaf", 466U, 8U, snap::Kind::regular, snap::Access::source_file},
     {"r50/d1/d2/d3/d4/d5/d6/leaf", 467U, 8U, snap::Kind::regular, snap::Access::source_file},
     {"r51/d1/d2/d3/d4/d5/d6/leaf", 468U, 8U, snap::Kind::regular, snap::Access::source_file},
     {"r52/d1/d2/d3/d4/d5/d6/leaf", 469U, 8U, snap::Kind::regular, snap::Access::source_file},
     {"r53/d1/d2/d3/d4/d5/d6/leaf", 470U, 8U, snap::Kind::regular, snap::Access::source_file},
     {"r54/d1/d2/d3/d4/d5/d6/leaf", 471U, 8U, snap::Kind::regular, snap::Access::source_file},
     {"r55/d1/d2/d3/d4/d5/d6/leaf", 472U, 8U, snap::Kind::regular, snap::Access::source_file},
     {"r56/d1/d2/d3/d4/d5/d6/leaf", 473U, 8U, snap::Kind::regular, snap::Access::source_file},
     {"r57/d1/d2/d3/d4/d5/d6/leaf", 474U, 8U, snap::Kind::regular, snap::Access::source_file},
     {"r58/d1/d2/d3/d4/d5/d6/leaf", 475U, 8U, snap::Kind::regular, snap::Access::source_file},
     {"r59/d1/d2/d3/d4/d5/d6/leaf", 476U, 8U, snap::Kind::regular, snap::Access::source_file},
     {"r60/d1/d2/d3/d4/d5/d6/leaf", 477U, 8U, snap::Kind::regular, snap::Access::source_file},
     {"r61/d1/d2/d3/d4/d5/d6/leaf", 478U, 8U, snap::Kind::regular, snap::Access::source_file},
     {"r62/d1/d2/d3/d4/d5/d6/leaf", 479U, 8U, snap::Kind::regular, snap::Access::source_file},
     {"r63/d1/d2/d3/d4/d5/d6/leaf", 480U, 8U, snap::Kind::regular, snap::Access::source_file}}};
constexpr std::array<snap::Index, 64U> p6_order{
    481U, 482U, 483U, 484U, 485U, 486U, 487U, 488U, 489U, 490U, 491U, 492U, 493U, 494U, 495U, 496U,
    497U, 498U, 499U, 500U, 501U, 502U, 503U, 504U, 505U, 506U, 507U, 508U, 509U, 510U, 511U, 512U,
    513U, 514U, 515U, 516U, 517U, 518U, 519U, 520U, 521U, 522U, 523U, 524U, 525U, 526U, 527U, 528U,
    529U, 530U, 531U, 532U, 533U, 534U, 535U, 536U, 537U, 538U, 539U, 540U, 541U, 542U, 543U, 544U};
constexpr std::array<std::size_t, 64U> p6_extents{
    16385U, 16385U, 16385U, 16385U, 16385U, 16385U, 16385U, 16385U, 16385U, 16385U, 16385U, 16385U, 16385U,
    16385U, 16385U, 16385U, 16385U, 16385U, 16385U, 16385U, 16385U, 16385U, 16385U, 16385U, 16385U, 16385U,
    16385U, 16385U, 16385U, 16385U, 16385U, 16385U, 16385U, 16385U, 16385U, 16385U, 16385U, 16385U, 16385U,
    16385U, 16385U, 16385U, 16385U, 16385U, 16385U, 16385U, 16385U, 16385U, 16385U, 16385U, 16385U, 16385U,
    16385U, 16385U, 16385U, 16385U, 16385U, 16385U, 16385U, 16385U, 16385U, 16385U, 16385U, 16321U};
constexpr std::array<std::string_view, 64U> p6_digests{
    "3e61c41ccb436d6f9540f440a4dda997915e9bca114bd9874d15a848ad0b3f36",
    "75a467af9f65e2f9ddb7dfa2aa05c1e2cce0b845f9b7e81a641bb2a2a731bc0e",
    "40b3c168166d5ca6660bfc409c77bcd68a0de3ded5b060669bff69eb64c34e14",
    "4d0ffc94c0a0d1bdd1083e20de5467be602381749eb5928541b2fc7a0b64c94f",
    "11e0540bd0b9ed1d0b92d7e3a962192682d2ac971a710bc211b84e312542ec2a",
    "dbfdc44bfa76fa26cf798ef1c8ba0359dc4f5d5a88ba01ab5c101cbd7e483e56",
    "c64a07d871d9522b36f5ea05631dbed22e9200048743c5cc744e45dd212ff92a",
    "0b9a2adeb5e1fd2934f93f519d16d848530e54a2196a459a9d793fe7a438f670",
    "49a739697886e5875bc6b2b728840c90449e3994f274760e128a4734ec361697",
    "0d52a9dd1a47eb334aba75b733759a557fc08a95a1660b8e0cd6af2ce9ef42b1",
    "c9e4da1da7ca6960198d80133079817f16aabb85e4cec198caa26630491a744d",
    "e5ec97c3c8564834f342b0e1ef9d51c2735d128e4a2b72684982a97b91f1885a",
    "f73eaaad7b8f363da10a288e34f9587ced0e69a4e8c0ce88c4c7f91a1dcf3c8f",
    "d0be309ae59d6ef0101953b6baeb1331c549d57916f1de356708554a8f43a7a6",
    "b58adb4c30eba36536971b08aa104ef8c93b60c2dd30d95d1cb8b02779337887",
    "24ecee197d11980769c08d9d954d97fd18ec707e2821bb4cfa28a0d25379170a",
    "00e0565ff01edbbcb599ae624307fd4b1f26c5dabdff90b4a82eb03ab4b8090a",
    "e0de01c5fe037909a1158316aca69c3f2f2b87a65165bc07a3d75c423e0bd857",
    "a1ac195f6106f198d9416ae7ff66fef3f4df05dd77626f9863594143b6a72816",
    "11bf39fedda6142a1f8d2e2860f0aca3021d4ffa31a098586cb556fb5220285d",
    "f2abbb085cb29a88a4b23b6c41f4f330ae9baa151392d905f34472501052a6f1",
    "f739967b93978bbf213c497902bd4bec9f6f5f4c0f3f168e9ea7b8c0cdae1f1c",
    "5fb4bb849fec2f3056ab2c39d80e874a04a90fdfaf61190e124189f182f5bf55",
    "44eac2e332000213d1f7eceff145de377c703792fcbfeee05b5b81d9e26b6105",
    "146a5762f33d8acb57e04084c803fcaf75a3c7bfa0c6ad26853e053291b5ead4",
    "231ed0f5ce73f5ab5fbc6b8e776e44515560e75273e7832407558ac1be663bb9",
    "38cd7cfd5493d8cba5e51d75d00014cb7763d8a95b84087c058cb3a40ad23dfb",
    "0865dbb960b4e8180fb2c433a2f922e91f6bc06c2ec149d293843625b10f773c",
    "b0c62007c16da64e8c9337791f5dc82a92784ba08d882de550e157024de0022b",
    "01befd4e0c2fe362a082ac70b8724b0082773e7876331e5ad6625c6dbd1218d4",
    "51534dd1dca8a7906ac3de5efa4bcc9363b127b79be6b5dbc4e20db37a44e54e",
    "c3daa7ce4d78fca1b77596233b3f87cb72d0a2ef9c218f896ed6e100f1ccc2ee",
    "4b9a863979ed4853229f68345e55583437d40c3b9411e349e784950e8bdd07bd",
    "8c278b412e7896945569055c65f9628ead18a6b28513ee8a1772fa33daa3a682",
    "356f36c7b43c6eabd87a1744cb201121f23ca951c151d4cd01bce650043af4cf",
    "c9043e7f4a74d700fbdbe72f3b05f4874cfea3748be2c22c0176189e03c3528d",
    "66e62628aea7c22f9941af0233f237fe6788ff20d0c286a07b3af083724775fb",
    "dbf0f87b1e2cdd9baf8f2a797840641bda2a9383705dd8c8749448c1f238c47d",
    "5beb121efeddc4b0af17d63c35d974b481c2263ceb57b65537defe5aeddf432f",
    "755506a4523cf21c2c17fd2d6d72ef91c862b340baee202ba4ae15d914fd98a4",
    "1a015393bdcce01866af4846de5f8dac0230554a99a0cb159c975da294f366db",
    "aed2ab7e99e918f796d9866c1b2162f462808c5eb9fcf782095af0603da2506b",
    "d32ba65da946558b471abaf9464ff2ca995fdb95296ca0f96e5eff7c6aa7a6a3",
    "5b19b8298c97512ae2d7e4cef57390b9086a4430d954bd8ba900fe990e584eaa",
    "cff6be6700f9893096764cf7f94b9d6366f0f154b1695914d0c0e14890e72ae8",
    "62b28df5d0238b9e456b02a16cc01aea3e8013d45c25cf831cc3836bf93d9560",
    "160d77592540930d6a0a9a8c8f1f94fb73f6b4d92922d48632e4e1533b765901",
    "514da394caa8b3f7c4dd9be3ab6ad5fe97b33a09d1d9968d93e4e0ec436a1e70",
    "b1c3385e0035f76159c3ba2bc3f9efcb23656f821d5912aa907e0a3ab12e728c",
    "6ed4b023b5eaf8eb40f612de285f5f8888a74ccf10187c880dec42940c8d293c",
    "3935824524adee49e441fe6e9e2c9631b77cda75b1035790e40f69b144b54536",
    "c6f98904a538dfa669a67e67fe25f5c0e7cfefb361176e1c15b33bfeb4b828ea",
    "b86a5df90790c230d3cb76a9065dcc4ec374c5755f9d7ec6fe853207a2204ed4",
    "4aaece558d64df9d14d51dfdfb33e7aa9a1b59eb9ab97666f33db89c4d281eba",
    "890cc8ffca17040eb98006ec990c65d9e04b14b4b5a95ae9298e6dfd8e5e27f9",
    "630c2598305f0b39b8a3ed1746c145f2977de89e0dacede00d1687da6699f9c7",
    "97e6f964801f0591e0c3094596f9c93094294bb6eb1ffa39ba9d74fbd7259959",
    "832084a231153dab6493b55f37373a20d5cab32281f0423ca869051dad3fa85c",
    "f189495cb6f9398ada6a29b78c9bd27f67ecae2414b3b9fda2b8d17df22a3554",
    "67a7047f4aeee296e9ea392f86b258828bca64a259c37d3a9ebd9af36cf5d210",
    "bd90c6cccbdc602bcba0b7f1363d235eae9b757b5429dd68c7fa3a4c425780e7",
    "8fb9bce9f62c9d32bf0194bea0e9731c7b833630747fd98a1bf8595e19276912",
    "fc6af143be836dadc9d7ed02568fb80323f7401cfd8de8ba225f6a974ec2d533",
    "5c17ed184e3e8d7e6660df234e98b0128617ab30abec900ca3a5cbfcc7286319"};
constexpr std::array<snap::Index, 529U> p6_selected{
    0U,   1U,   3U,   5U,   7U,   9U,   11U,  13U,  15U,  17U,  19U,  21U,  23U,  25U,  27U,  29U,  31U,  33U,  34U,
    35U,  36U,  37U,  38U,  39U,  40U,  41U,  42U,  43U,  44U,  45U,  46U,  47U,  48U,  49U,  50U,  51U,  52U,  53U,
    54U,  55U,  56U,  57U,  58U,  59U,  60U,  61U,  62U,  63U,  64U,  65U,  66U,  67U,  68U,  69U,  70U,  71U,  72U,
    73U,  74U,  75U,  76U,  77U,  78U,  79U,  80U,  81U,  82U,  83U,  84U,  85U,  86U,  87U,  88U,  89U,  90U,  91U,
    92U,  93U,  94U,  95U,  96U,  97U,  98U,  99U,  100U, 101U, 102U, 103U, 104U, 105U, 106U, 107U, 108U, 109U, 110U,
    111U, 112U, 113U, 114U, 115U, 116U, 117U, 118U, 119U, 120U, 121U, 122U, 123U, 124U, 125U, 126U, 127U, 128U, 129U,
    130U, 131U, 132U, 133U, 134U, 135U, 136U, 137U, 138U, 139U, 140U, 141U, 142U, 143U, 144U, 145U, 146U, 147U, 148U,
    149U, 150U, 151U, 152U, 153U, 154U, 155U, 156U, 157U, 158U, 159U, 160U, 161U, 162U, 163U, 164U, 165U, 166U, 167U,
    168U, 169U, 170U, 171U, 172U, 173U, 174U, 175U, 176U, 177U, 178U, 179U, 180U, 181U, 182U, 183U, 184U, 185U, 186U,
    187U, 188U, 189U, 190U, 191U, 192U, 193U, 194U, 195U, 196U, 197U, 198U, 199U, 200U, 201U, 202U, 203U, 204U, 205U,
    206U, 207U, 208U, 209U, 210U, 211U, 212U, 213U, 214U, 215U, 216U, 217U, 218U, 219U, 220U, 221U, 222U, 223U, 224U,
    225U, 226U, 227U, 228U, 229U, 230U, 231U, 232U, 233U, 234U, 235U, 236U, 237U, 238U, 239U, 240U, 241U, 242U, 243U,
    244U, 245U, 246U, 247U, 248U, 249U, 250U, 251U, 252U, 253U, 254U, 255U, 256U, 257U, 258U, 259U, 260U, 261U, 262U,
    263U, 264U, 265U, 266U, 267U, 268U, 269U, 270U, 271U, 272U, 273U, 274U, 275U, 276U, 277U, 278U, 279U, 280U, 281U,
    282U, 283U, 284U, 285U, 286U, 287U, 288U, 289U, 290U, 291U, 292U, 293U, 294U, 295U, 296U, 297U, 298U, 299U, 300U,
    301U, 302U, 303U, 304U, 305U, 306U, 307U, 308U, 309U, 310U, 311U, 312U, 313U, 314U, 315U, 316U, 317U, 318U, 319U,
    320U, 321U, 322U, 323U, 324U, 325U, 326U, 327U, 328U, 329U, 330U, 331U, 332U, 333U, 334U, 335U, 336U, 337U, 338U,
    339U, 340U, 341U, 342U, 343U, 344U, 345U, 346U, 347U, 348U, 349U, 350U, 351U, 352U, 353U, 354U, 355U, 356U, 357U,
    358U, 359U, 360U, 361U, 362U, 363U, 364U, 365U, 366U, 367U, 368U, 369U, 370U, 371U, 372U, 373U, 374U, 375U, 376U,
    377U, 378U, 379U, 380U, 381U, 382U, 383U, 384U, 385U, 386U, 387U, 388U, 389U, 390U, 391U, 392U, 393U, 394U, 395U,
    396U, 397U, 398U, 399U, 400U, 401U, 402U, 403U, 404U, 405U, 406U, 407U, 408U, 409U, 410U, 411U, 412U, 413U, 414U,
    415U, 416U, 417U, 418U, 419U, 420U, 421U, 422U, 423U, 424U, 425U, 426U, 427U, 428U, 429U, 430U, 431U, 432U, 433U,
    434U, 435U, 436U, 437U, 438U, 439U, 440U, 441U, 442U, 443U, 444U, 445U, 446U, 447U, 448U, 449U, 450U, 451U, 452U,
    453U, 454U, 455U, 456U, 457U, 458U, 459U, 460U, 461U, 462U, 463U, 464U, 465U, 466U, 467U, 468U, 469U, 470U, 471U,
    472U, 473U, 474U, 475U, 476U, 477U, 478U, 479U, 480U, 481U, 482U, 483U, 484U, 485U, 486U, 487U, 488U, 489U, 490U,
    491U, 492U, 493U, 494U, 495U, 496U, 497U, 498U, 499U, 500U, 501U, 502U, 503U, 504U, 505U, 506U, 507U, 508U, 509U,
    510U, 511U, 512U, 513U, 514U, 515U, 516U, 517U, 518U, 519U, 520U, 521U, 522U, 523U, 524U, 525U, 526U, 527U, 528U,
    529U, 530U, 531U, 532U, 533U, 534U, 535U, 536U, 537U, 538U, 539U, 540U, 541U, 542U, 543U, 544U};
constexpr std::array<Fixture, 7U> fixtures{
    {{"siblings-destination-gap", "Q:\\Input", "Q:\\Output", p0_files, p0_nodes, p0_order, p0_extents, p0_digests,
      p0_selected, 1U, 2U, 3U, 1U, 51U, 56U},
     {"shared-ancestor-interleaved", "Q:\\A\\Zulu", "Q:\\A\\Alpha\\B", p1_files, p1_nodes, p1_order, p1_extents,
      p1_digests, p1_selected, 3U, 4U, 5U, 2U, 138U, 146U},
     {"unshared-deep-before-source", "Q:\\Zulu\\Inner\\Source", "Q:\\Alpha", p2_files, p2_nodes, p2_order, p2_extents,
      p2_digests, p2_selected, 4U, 1U, 5U, 1U, 138U, 146U},
     {"source-before-destination", "Q:\\A\\Source", "Q:\\Z\\Output", p3_files, p3_nodes, p3_order, p3_extents,
      p3_digests, p3_selected, 3U, 4U, 5U, 1U, 79U, 86U},
     {"shared-depth15", "Q:\\D00\\D01\\D02\\D03\\D04\\D05\\D06\\D07\\D08\\D09\\D10\\D11\\D12\\D13\\D14\\S",
      "Q:\\D00\\D01\\D02\\D03\\D04\\D05\\D06\\D07\\D08\\D09\\D10\\D11\\D12\\D13\\D14\\T", p4_files, p4_nodes, p4_order,
      p4_extents, p4_digests, p4_selected, 16U, 17U, 18U, 1U, 113U, 134U},
     {"same-root-old-valid", "Q:\\Input", "Q:\\Input", p5_files, p5_nodes, p5_order, p5_extents, p5_digests,
      p5_selected, 1U, 1U, 2U, 0U, 0U, 0U},
     {"max-distinct-depth16-full-64-448",
      "Q:\\S00\\S01\\S02\\S03\\S04\\S05\\S06\\S07\\S08\\S09\\S10\\S11\\S12\\S13\\S14\\S15",
      "Q:\\T00\\T01\\T02\\T03\\T04\\T05\\T06\\T07\\T08\\T09\\T10\\T11\\T12\\T13\\T14\\T15", p6_files, p6_nodes,
      p6_order, p6_extents, p6_digests, p6_selected, 31U, 32U, 33U, 448U, 3759U, 4288U}}};
std::size_t checks{};
std::string_view current_case{};
void require(bool v, std::string_view reason) noexcept {
    ++checks;
    if (v)
        return;
    std::fprintf(stderr, "source-only roster fixture %.*s: %.*s\n", static_cast<int>(current_case.size()),
                 current_case.data(), static_cast<int>(reason.size()), reason.data());
    std::exit(1);
}
bool in(std::span<const Index> s, Index i) noexcept {
    return std::find(s.begin(), s.end(), i) != s.end();
}
Token owner(Index i) noexcept {
    return static_cast<Token>(i) + 1U;
}
snap::Identity identity(Index i) noexcept {
    return {77U, 0x2000U + i, 0x1000U + i};
}
snap::Digest digest(std::string_view hex) noexcept {
    snap::Digest out{};
    const auto value = [](char c) noexcept -> unsigned {
        if (c >= '0' && c <= '9')
            return static_cast<unsigned>(c - '0');
        return static_cast<unsigned>(c - 'a' + 10);
    };
    for (std::size_t i = 0U; i < out.size(); ++i)
        out[i] = static_cast<Byte>(value(hex[2U * i]) * 16U + value(hex[2U * i + 1U]));
    return out;
}
Byte pattern(std::size_t j, std::size_t k) noexcept {
    return static_cast<Byte>((17U * j + 29U * (k % 251U) + 3U * ((k >> 8U) % 251U)) & 255U);
}
enum class Fault { none, open_refuse, open_unknown, mark_mismatch, short_read, close_unknown };
class Fake final : public snap::Backend {
  public:
    Fake(const Fixture& f, bool source_only, Fault fault = Fault::none) noexcept
        : f_(f), source_only_(source_only), fault_(fault) {}
    std::array<Trace, snap::max_callbacks> trace{};
    std::array<bool, snap::max_owners> live{};
    std::array<unsigned, snap::max_owners> marks{};
    std::size_t calls{}, absence_calls{}, hash_runs{}, hash_cursor{}, read_cursor{};
    Index active{snap::no_node};
    unsigned active_pass{};
    bool hash_live{}, hash_finished{}, after_hash_mark{}, read_eof{};
    [[nodiscard]] bool allowed(Index i) const noexcept {
        return i < f_.nodes.size() && (!source_only_ || in(f_.selected, i));
    }
    void add(Trace t) noexcept {
        require(calls < trace.size(), "bounded neutral trace");
        trace[calls++] = t;
    }
    [[nodiscard]] std::size_t ordinal(Index i) const noexcept {
        return static_cast<std::size_t>(std::find(f_.order.begin(), f_.order.end(), i) - f_.order.begin());
    }
    [[nodiscard]] snap::Open open_node(Index i, snap::NodeView node, Token parent) noexcept override {
        require(allowed(i) && !live[i] && node.path == f_.nodes[i].path && node.parent == f_.nodes[i].parent &&
                    node.kind == f_.nodes[i].kind && node.access == f_.nodes[i].access &&
                    parent == (node.parent == snap::no_node ? 0U : owner(node.parent)) &&
                    (node.parent == snap::no_node || live[node.parent]),
                "open exact selected index and parent");
        add({Event::open, i, 0U, static_cast<std::size_t>(parent)});
        if (i == 3U && fault_ == Fault::open_refuse)
            return {Outcome::known_refused, 0U};
        live[i] = true;
        if (i == 3U && fault_ == Fault::open_unknown)
            return {Outcome::unknown, owner(i)};
        return {Outcome::known_ok, owner(i)};
    }
    [[nodiscard]] snap::Observation mark_node(Index i, Token token) noexcept override {
        require(allowed(i) && live[i] && token == owner(i), "mark exact selected owner");
        const auto first = marks[i]++ == 0U;
        const auto kind = first                               ? Event::mark_first
                          : after_hash_mark                   ? Event::mark_repeat
                          : hash_runs == 2U * f_.order.size() ? Event::mark_final
                                                              : Event::mark_repeat;
        if (after_hash_mark)
            after_hash_mark = false;
        add({kind, i});
        const auto& row = f_.nodes[i];
        const bool directory = row.kind != snap::Kind::regular;
        snap::Mark m{};
        m.identity = identity(i);
        m.parent = row.parent == snap::no_node ? snap::Identity{} : identity(row.parent);
        m.kind = row.kind;
        m.attributes = directory ? 0x10U : 0x20U;
        m.links = 1U;
        m.extent = directory ? 0U : f_.extents[ordinal(i)];
        m.stream_extent = m.extent;
        m.streams = directory ? snap::StreamShape::closed_none : snap::StreamShape::closed_unnamed;
        m.created = 10;
        m.written = 20;
        m.changed = 30;
        m.local_ntfs = m.exact_name = m.ordinary = m.no_reparse = m.deny_write_delete = m.case_insensitive = true;
        m.private_destination_acl = i == f_.destination_index && !source_only_;
        if (i == 4U && first && fault_ == Fault::mark_mismatch)
            m.ordinary = false;
        return {Outcome::known_ok, m};
    }
    [[nodiscard]] Outcome seek_zero(Index i, Token token, unsigned pass) noexcept override {
        require(allowed(i) && live[i] && token == owner(i) && ordinal(i) < f_.order.size() &&
                    (pass == 1U || pass == 2U) && !hash_live,
                "seek exact file and pass");
        active = i;
        active_pass = pass;
        read_cursor = 0U;
        hash_cursor = 0U;
        read_eof = false;
        hash_finished = false;
        add({Event::seek, i, pass});
        return Outcome::known_ok;
    }
    [[nodiscard]] snap::Open hash_begin(Index i, unsigned pass) noexcept override {
        require(i == active && pass == active_pass && !hash_live, "hash begin exact pass");
        add({Event::hash_begin, i, pass});
        hash_live = true;
        return {Outcome::known_ok, 10000U + 2U * owner(i) + pass};
    }
    [[nodiscard]] snap::Read read(Index i, Token token, unsigned pass, std::size_t at,
                                  snap::Output out) noexcept override {
        require(allowed(i) && live[i] && token == owner(i) && i == active && active_pass == pass && hash_live &&
                    at == read_cursor && at <= f_.extents[ordinal(i)],
                "exact read position");
        const auto j = ordinal(i), extent = f_.extents[j];
        const bool eof = at == extent;
        require(out.size() == (eof ? 1U : std::min(snap::scratch_bytes, extent - at)), "exact read extent");
        add({Event::read, i, pass, at, out.size(), eof});
        if (eof) {
            read_eof = true;
            return {Outcome::known_ok, 0U};
        }
        auto n = out.size();
        if (fault_ == Fault::short_read && i == 5U && pass == 1U && at == 0U)
            --n;
        for (std::size_t k = 0U; k < n; ++k)
            out[k] = pattern(j, at + k);
        read_cursor += n;
        return {Outcome::known_ok, n};
    }
    [[nodiscard]] Outcome hash_update(Token token, snap::View bytes) noexcept override {
        require(hash_live && token == 10000U + 2U * owner(active) + active_pass && read_cursor >= hash_cursor &&
                    bytes.size() == read_cursor - hash_cursor,
                "exact hash range");
        bool same = true;
        const auto j = ordinal(active);
        for (std::size_t k = 0U; k < bytes.size(); ++k)
            if (bytes[k] != pattern(j, hash_cursor + k))
                same = false;
        require(same, "exact held synthetic bytes");
        add({Event::hash_update, active, active_pass, 0U, bytes.size()});
        hash_cursor += bytes.size();
        return Outcome::known_ok;
    }
    [[nodiscard]] snap::HashValue hash_finish(Token token) noexcept override {
        require(hash_live && token == 10000U + 2U * owner(active) + active_pass && read_eof &&
                    hash_cursor == f_.extents[ordinal(active)],
                "hash finish complete exact EOF");
        add({Event::hash_finish, active, active_pass});
        hash_finished = true;
        return {Outcome::known_ok, digest(f_.digests[ordinal(active)])};
    }
    [[nodiscard]] Outcome hash_retire(Token token) noexcept override {
        require(hash_live && token == 10000U + 2U * owner(active) + active_pass, "known hash retire");
        add({Event::hash_retire, active, active_pass});
        hash_live = false;
        if (hash_finished) {
            ++hash_runs;
            after_hash_mark = true;
        }
        return Outcome::known_ok;
    }
    [[nodiscard]] snap::Advisory destination_absence(Token token, std::string_view final,
                                                     std::string_view stage) noexcept override {
        ++absence_calls;
        require(!source_only_ && token == owner(f_.destination_index) && live[f_.destination_index] &&
                    final == "final.flzip" && stage == "stage.tmp",
                "only original default exact destination advisory");
        add({Event::absence, f_.destination_index});
        return snap::Advisory::known_absent;
    }
    [[nodiscard]] Outcome close_node(Index i, Token token) noexcept override {
        require(allowed(i) && live[i] && token == owner(i) && !hash_live, "close exact selected owner");
        require(std::none_of(live.begin() + static_cast<std::ptrdiff_t>(i) + 1, live.end(), [](bool v) { return v; }),
                "reverse held order");
        add({Event::close, i});
        if (i == 4U && fault_ == Fault::close_unknown)
            return Outcome::unknown;
        live[i] = false;
        return Outcome::known_ok;
    }

  private:
    const Fixture& f_;
    bool source_only_;
    Fault fault_;
};
std::vector<Index> full_indices(const Fixture& f) {
    std::vector<Index> a;
    for (std::size_t i = 0U; i < f.nodes.size(); ++i)
        a.push_back(static_cast<Index>(i));
    return a;
}
std::vector<Trace> expected(const Fixture& f, std::span<const Index> selected, bool source_only) {
    std::vector<Trace> t;
    for (const auto i : selected) {
        t.push_back({Event::open, i, 0U,
                     static_cast<std::size_t>(f.nodes[i].parent == snap::no_node ? 0U : owner(f.nodes[i].parent))});
        t.push_back({Event::mark_first, i});
    }
    for (std::size_t j = 0U; j < f.order.size(); ++j) {
        const auto i = f.order[j];
        const auto extent = f.extents[j];
        for (unsigned pass = 1U; pass <= 2U; ++pass) {
            t.push_back({Event::mark_repeat, i});
            t.push_back({Event::seek, i, pass});
            t.push_back({Event::hash_begin, i, pass});
            for (std::size_t at = 0U; at < extent;) {
                const auto n = std::min(snap::scratch_bytes, extent - at);
                t.push_back({Event::read, i, pass, at, n, false});
                t.push_back({Event::hash_update, i, pass, 0U, n});
                at += n;
            }
            t.push_back({Event::read, i, pass, extent, 1U, true});
            t.push_back({Event::hash_finish, i, pass});
            t.push_back({Event::hash_retire, i, pass});
            t.push_back({Event::mark_repeat, i});
        }
    }
    for (const auto i : selected)
        t.push_back({Event::mark_final, i});
    if (!source_only)
        t.push_back({Event::absence, f.destination_index});
    for (std::size_t j = selected.size(); j > 0U; --j)
        t.push_back({Event::close, selected[j - 1U]});
    return t;
}
void exact_trace(const Fake& b, std::span<const Trace> want) {
    require(b.calls == want.size(), "exact trace length");
    for (std::size_t i = 0U; i < want.size(); ++i)
        require(b.trace[i] == want[i], "exact trace row");
}
void plan_check(const snap::Plan& p, const Fixture& f) {
    require(p.count() == f.nodes.size() && p.absolute_count() == f.absolute &&
                p.directory_count() == f.relative_directories && p.file_count() == f.order.size() &&
                p.source() == f.source_index && p.destination() == f.destination_index,
            "original immutable plan geometry");
    for (std::size_t i = 0U; i < f.nodes.size(); ++i) {
        const auto a = p.node(i);
        const auto& b = f.nodes[i];
        require(a.path == b.path && a.parent == b.parent && a.depth == b.depth && a.kind == b.kind &&
                    a.access == b.access,
                "frozen Plan row");
    }
    for (std::size_t i = 0U; i < f.order.size(); ++i)
        require(p.file(i) == f.order[i], "frozen lexical file order");
}
void positive(const Fixture& f) {
    current_case = f.id;
    std::atomic_bool stop{false};
    auto p = std::make_unique<snap::Plan>();
    require(snap::make_plan({f.source, f.destination, "final.flzip", "stage.tmp", f.files}, *p, stop) ==
                snap::PlanStatus::ok,
            "original Plan");
    plan_check(*p, f);
    snap::SourceRoster selection;
    const bool source_ok = !f.selected.empty();
    require(snap::derive_source_roster(*p, selection) ==
                (source_ok ? snap::SourceRosterStatus::ok : snap::SourceRosterStatus::input),
            "distinct source scope");
    require(snap::derive_source_roster(*p, selection) == snap::SourceRosterStatus::used, "single-use selection");
    require(selection.ready_for(*p) == source_ok && selection.count() == f.selected.size(), "exact selected count");
    for (std::size_t i = 0U; i < f.nodes.size(); ++i)
        require(selection.contains(static_cast<Index>(i)) == in(f.selected, static_cast<Index>(i)),
                "exact mask and omitted");
    for (std::size_t i = 0U; i < f.selected.size(); ++i)
        require(selection.index(i) == f.selected[i], "exact selected original index");
    require(selection.index(selection.count()) == snap::no_node, "bounded missing index");
    auto original = full_indices(f);
    for (const bool source_mode : std::array<bool, 2U>{false, true}) {
        auto b = std::make_unique<Fake>(f, source_mode);
        auto s = std::make_unique<snap::State>();
        const auto result =
            source_mode ? snap::observe_source_only(*p, selection, *b, *s, stop) : snap::observe(*p, *b, *s, stop);
        if (source_mode && !source_ok) {
            require(result == Status::input && b->calls == 0U && s->status() == Status::unused &&
                        snap::retire(*b, *s) == Status::unused,
                    "same-root source-only input, no callback");
            continue;
        }
        const auto selected = source_mode ? f.selected : std::span<const Index>(original);
        auto want = expected(f, selected, source_mode);
        const auto ready_count = want.size() - selected.size();
        if (source_mode)
            require(ready_count == f.normal && want.size() == f.total, "frozen source trace geometry");
        require(result == Status::ready && s->calls() == ready_count && s->polls() == ready_count + 1U &&
                    b->calls == ready_count && b->absence_calls == (source_mode ? 0U : 1U) &&
                    s->slots().size() == f.nodes.size(),
                "exact ready, scope and polls");
        std::size_t logical = 0U;
        for (std::size_t j = 0U; j < f.order.size(); ++j) {
            logical += f.extents[j];
            require(s->digests()[j] == digest(f.digests[j]), "exact digest");
        }
        require(s->logical_extent() == logical, "exact logical total");
        for (std::size_t i = 0U; i < f.nodes.size(); ++i) {
            const auto v = s->slots()[i];
            if (in(selected, static_cast<Index>(i)))
                require(v.life == snap::Life::held && v.owner == owner(static_cast<Index>(i)) && b->live[i],
                        "exact held source or original owner");
            else
                require(v.life == snap::Life::empty && v.owner == 0U && v.admitted == snap::Mark{} && !b->live[i],
                        "omitted exact empty");
        }
        require(snap::retire(*b, *s) == Status::retired && s->calls() == want.size() && s->digests().empty(),
                "known reverse retirement");
        exact_trace(*b, want);
        const auto frozen = b->calls;
        require(snap::retire(*b, *s) == Status::retired && b->calls == frozen, "no retirement successor");
    }
}
void lifecycle() {
    const auto& f = fixtures[0];
    std::atomic_bool stop{false};
    auto p = std::make_unique<snap::Plan>();
    require(snap::make_plan({f.source, f.destination, "final.flzip", "stage.tmp", f.files}, *p, stop) ==
                snap::PlanStatus::ok,
            "lifecycle Plan");
    snap::SourceRoster selection;
    require(snap::derive_source_roster(*p, selection) == snap::SourceRosterStatus::ok, "lifecycle selection");
    const auto all = expected(f, f.selected, true);
    const auto prefix = [&](Event op, Index i, unsigned pass = 0U) {
        const auto q = std::find_if(all.begin(), all.end(),
                                    [&](const Trace& x) { return x.op == op && x.i == i && x.pass == pass; });
        require(q != all.end(), "frozen trace position");
        return std::vector<Trace>(all.begin(), q + 1);
    };
    const auto close = [&](std::vector<Trace>& t, std::span<const Index> order) {
        for (auto i : order)
            t.push_back({Event::close, i});
    };
    constexpr std::array<Fault, 5U> faults{Fault::open_refuse, Fault::open_unknown, Fault::mark_mismatch,
                                           Fault::short_read, Fault::close_unknown};
    constexpr std::array<std::string_view, 5U> names{"known_open_refusal_original3", "unknown_open_original3",
                                                     "first_mark_mismatch_original4", "first_read_short_original5",
                                                     "unknown_reverse_close_original4"};
    constexpr std::array<Status, 5U> results{Status::known_refused, Status::unknown, Status::metadata,
                                             Status::integrity, Status::unknown};
    for (std::size_t j = 0U; j < faults.size(); ++j) {
        current_case = names[j];
        auto b = std::make_unique<Fake>(f, true, faults[j]);
        auto s = std::make_unique<snap::State>();
        auto status = snap::observe_source_only(*p, selection, *b, *s, stop);
        std::vector<Trace> want;
        if (j == 0U) {
            want = prefix(Event::open, 3U);
            constexpr std::array<Index, 2U> a{1U, 0U};
            close(want, a);
        } else if (j == 1U)
            want = prefix(Event::open, 3U);
        else if (j == 2U) {
            want = prefix(Event::mark_first, 4U);
            constexpr std::array<Index, 4U> a{4U, 3U, 1U, 0U};
            close(want, a);
        } else if (j == 3U) {
            want = prefix(Event::read, 5U, 1U);
            want.push_back({Event::hash_retire, 5U, 1U});
            constexpr std::array<Index, 5U> a{5U, 4U, 3U, 1U, 0U};
            close(want, a);
        } else {
            require(status == Status::ready, "known ready before close fault");
            status = snap::retire(*b, *s);
            want = prefix(Event::close, 4U);
        }
        require(status == results[j] && b->absence_calls == 0U, "frozen terminal disposition");
        exact_trace(*b, want);
        const auto slots = s->slots();
        require(slots[2U].life == snap::Life::empty && slots[2U].owner == 0U && !b->live[2U],
                "destination never acquired on fault");
        if (j == 1U)
            require(slots[3U].life == snap::Life::unknown && slots[0U].life == snap::Life::held &&
                        slots[1U].life == snap::Life::held,
                    "unknown acquisition retained");
        else if (j == 4U)
            require(slots[5U].life == snap::Life::closed && slots[4U].life == snap::Life::unknown &&
                        slots[0U].life == snap::Life::held && slots[1U].life == snap::Life::held &&
                        slots[3U].life == snap::Life::held,
                    "unknown close retained");
        else
            require(std::none_of(b->live.begin(), b->live.end(), [](bool v) { return v; }), "known all close");
        const auto frozen = b->calls;
        require(snap::retire(*b, *s) == status && b->calls == frozen, "no terminal successor");
    }
    current_case = "stop-before-first";
    stop.store(true);
    auto b = std::make_unique<Fake>(f, true);
    auto s = std::make_unique<snap::State>();
    require(snap::observe_source_only(*p, selection, *b, *s, stop) == Status::stopped && b->calls == 0U &&
                b->absence_calls == 0U,
            "no callback before cooperative stop");
    require(snap::retire(*b, *s) == Status::stopped && b->calls == 0U, "stop terminal");
}
struct Bad {
    std::string_view source, destination;
    std::array<std::string_view, 2U> files;
    std::size_t count;
    snap::PlanStatus status;
};
constexpr std::array<Bad, 7U> bad{{{"Q:\\A", "Q:\\A\\B", {"a", ""}, 1U, snap::PlanStatus::nested_root},
                                   {"Q:\\A", "R:\\B", {"a", ""}, 1U, snap::PlanStatus::volume},
                                   {"Q:\\Case\\A", "Q:\\case\\B", {"a", ""}, 1U, snap::PlanStatus::root_alias},
                                   {"Q:\\A", "Q:\\B", {"Docs/a", "docs/b"}, 2U, snap::PlanStatus::relative_alias},
                                   {"Q:\\A", "Q:\\A", {"final.flzip/a", ""}, 1U, snap::PlanStatus::destination_alias},
                                   {"Q:\\A", "Q:\\B", {"a", "a"}, 2U, snap::PlanStatus::duplicate},
                                   {"Q:\\A", "Q:\\B", {"", ""}, 0U, snap::PlanStatus::count}}};
void refusals() {
    for (const auto& row : bad) {
        current_case = "old Plan refusal";
        std::atomic_bool stop{false};
        auto p = std::make_unique<snap::Plan>();
        require(snap::make_plan({row.source, row.destination, "final.flzip", "stage.tmp",
                                 std::span<const std::string_view>(row.files).first(row.count)},
                                *p, stop) == row.status,
                "preserve exact old lexical refusal");
        snap::SourceRoster selection;
        require(snap::derive_source_roster(*p, selection) == snap::SourceRosterStatus::input &&
                    !selection.ready_for(*p),
                "no profile without original Plan");
        require(snap::derive_source_roster(*p, selection) == snap::SourceRosterStatus::used,
                "terminal profile refusal");
        auto b = std::make_unique<Fake>(fixtures[0], true);
        auto s = std::make_unique<snap::State>();
        require(snap::observe_source_only(*p, selection, *b, *s, stop) == Status::input && b->calls == 0U &&
                    s->status() == Status::unused,
                "invalid plan no callback");
    }
}
}  // namespace
int main() {
    for (const auto& f : fixtures)
        positive(f);
    lifecycle();
    refusals();
    std::printf("ZIP_SOURCE_ONLY_RETAINED_ROSTER_R0 positive=6 old=7 sameRootRefusal=1 priorRefusal=7 lifecycle=6 "
                "destinationCallbacks=0 maxNodes=529 maxNormal=3759 checks=%zu native=NOT_RUN output=NOT_RUN\n",
                checks);
}
