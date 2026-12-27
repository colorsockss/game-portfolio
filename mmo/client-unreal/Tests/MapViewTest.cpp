// 미니맵과 지도의 모델(World/MapView, 76)을 UE 없이 본다. run.mjs가 빌드하고 실행한다.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "World/MapView.h"

namespace
{
	int Failures = 0;

	void Expect(bool bCondition, const char* What)
	{
		if (!bCondition)
		{
			std::printf("FAIL: %s\n", What);
			++Failures;
		}
	}

	bool Near(double A, double B)
	{
		return std::abs(A - B) < 1e-9;
	}

	constexpr int32_t M = 32;

	/** 8 m 필드(−4..4 m). 구역 2는 x ≥ 0인 칸이고, 칸 (−4, 3)(북서 끝)이 막혔다. */
	MmoWorld::FFieldMap Field()
	{
		portfolio::mmo::data::MapGrid Grid;
		Grid.set_width(8);
		Grid.set_depth(8);
		Grid.set_origin_x(-4);
		Grid.set_origin_z(-4);
		std::string Cells(64, '\0');
		Cells[7 * 8 + 0] = 1;
		Grid.set_cells(Cells);
		google::protobuf::RepeatedPtrField<portfolio::mmo::data::ZonesRow> Zones;
		portfolio::mmo::data::ZonesRow* Zone = Zones.Add();
		Zone->set_id(2);
		Zone->set_min_x(0);
		Zone->set_min_z(-4);
		Zone->set_max_x(4);
		Zone->set_max_z(4);
		return *MmoWorld::FFieldMap::Make(8, Zones, Grid);
	}

	/** 필드의 네 모서리와 가운데의 좌표 변환. 지도의 위가 북(+z)이다. */
	void CornersAndCenterMapToTheSquare()
	{
		const MmoWorld::FFieldMap Map = Field();
		const auto Center = MmoWorld::FMapView::ToMap(Map, 0, 0);
		const auto NorthWest = MmoWorld::FMapView::ToMap(Map, -4 * M, 4 * M);
		const auto SouthEast = MmoWorld::FMapView::ToMap(Map, 4 * M, -4 * M);
		const auto NorthEast = MmoWorld::FMapView::ToMap(Map, 4 * M, 4 * M);
		const auto SouthWest = MmoWorld::FMapView::ToMap(Map, -4 * M, -4 * M);
		Expect(Near(Center.first, 0.5) && Near(Center.second, 0.5), "the origin is the middle");
		Expect(Near(NorthWest.first, 0) && Near(NorthWest.second, 0), "the north-west corner is the top left");
		Expect(Near(SouthEast.first, 1) && Near(SouthEast.second, 1), "the south-east corner is the bottom right");
		Expect(Near(NorthEast.first, 1) && Near(NorthEast.second, 0) && Near(SouthWest.first, 0) && Near(SouthWest.second, 1), "the other corners");
		const auto [U, V] = MmoWorld::FMapView::ToMap(Map, 3 * M, -2 * M);
		Expect(MmoWorld::FMapView::ToField(Map, U, V) == std::make_pair(3 * M, -2 * M), "a point on the map leads back to its place");
	}

	/** 픽셀은 칸마다 하나이고 0행이 북쪽 끝이다. 막힌 칸은 Blocked, 아니면 구역 번호다. */
	void PixelsFollowBlockedCellsAndZones()
	{
		const std::vector<uint8_t> Pixels = MmoWorld::FMapView::Pixels(Field());
		Expect(Pixels.size() == 64, "one pixel per cell");
		Expect(Pixels[0] == MmoWorld::FMapView::Blocked, "the blocked north-west cell is dark");
		Expect(Pixels[1] == 0 && Pixels[4] == 2 && Pixels[63] == 2 && Pixels[56] == 0, "open cells carry their zone");
	}

	/** 점: 나(방향은 도)와 Npcs의 자리(칸의 가운데)와 역할. */
	void PointsAreMeAndTheTableNpcs()
	{
		MmoData::FGameData Data;
		portfolio::mmo::data::NpcsRow* Npc = Data.Npcs.add_rows();
		Npc->set_x(1);
		Npc->set_z(-2);
		Npc->set_role(portfolio::mmo::data::NPC_ROLE_SHOP);
		const std::vector<MmoWorld::FMapPoint> Points = MmoWorld::FMapView::Points(Field(), Data, 0, 0, 64);
		Expect(Points.size() == 2 && Points[0].Kind == MmoWorld::FMapPoint::EKind::Self && Near(Points[0].YawDegrees, 90), "my point faces east at yaw 64");
		Expect(Points[1].Kind == MmoWorld::FMapPoint::EKind::Npc && Points[1].Role == portfolio::mmo::data::NPC_ROLE_SHOP && Near(Points[1].U, 5.5 / 8) && Near(Points[1].V, 5.5 / 8),
			"an NPC is drawn at its cell's middle with its role");
	}

	/** 미니맵의 빨간 점: 살아 있는 몬스터만이다. 죽은 몬스터, 플레이어, 보스는 아니다. */
	void LivingMonstersGetTheirOwnDots()
	{
		MmoData::FGameData Data;
		for (const auto Kind : { portfolio::mmo::data::MONSTER_KIND_NORMAL, portfolio::mmo::data::MONSTER_KIND_BOSS })
		{
			portfolio::mmo::data::MonstersRow* Row = Data.Monsters.add_rows();
			Row->set_id(Kind == portfolio::mmo::data::MONSTER_KIND_BOSS ? 2 : 1);
			Row->set_kind(Kind);
		}
		portfolio::mmo::Packet Packet;
		uint32_t Id = 10;
		const auto Enter = [&](portfolio::mmo::EntityKind Kind, uint32_t Template, bool bDead)
		{
			portfolio::mmo::EntityEnter* Entity = Packet.mutable_entities_enter()->add_entities();
			Entity->set_id(Id++);
			Entity->set_kind(Kind);
			Entity->set_template_id(Template);
			Entity->set_dead(bDead);
			Entity->set_x(2 * M);
			Entity->set_z(-1 * M);
		};
		Enter(portfolio::mmo::ENTITY_KIND_MONSTER, 1, false);
		Enter(portfolio::mmo::ENTITY_KIND_MONSTER, 1, true);
		Enter(portfolio::mmo::ENTITY_KIND_MONSTER, 2, false);
		Enter(portfolio::mmo::ENTITY_KIND_PLAYER, 0, false);
		MmoWorld::FWorldState World;
		World.Apply(Packet, 0);
		const auto Monsters = MmoWorld::FMapView::Monsters(World, Data, 0);
		Expect(Monsters.size() == 1 && Monsters[0] == std::make_pair(2 * M, -1 * M), "only the living ordinary monster is listed");
		const auto Points = MmoWorld::FMapView::Points(Field(), Data, 0, 0, 0, {}, {}, std::make_pair(0, 0), Monsters);
		Expect(Points.size() == 3 && Points[1].Kind == MmoWorld::FMapPoint::EKind::Monster && Near(Points[1].U, 6.0 / 8) && Near(Points[1].V, 5.0 / 8)
			&& Points[2].Kind == MmoWorld::FMapPoint::EKind::Goal, "a monster is a dot before the goal");
	}
}

int main()
{
	CornersAndCenterMapToTheSquare();
	PixelsFollowBlockedCellsAndZones();
	PointsAreMeAndTheTableNpcs();
	LivingMonstersGetTheirOwnDots();
	if (Failures > 0)
	{
		return EXIT_FAILURE;
	}
	std::printf("MapView tests passed\n");
	return EXIT_SUCCESS;
}
