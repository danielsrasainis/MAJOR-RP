/*****************************************************************************
 *
 *  PROJECT:     Portland RP (Multi Theft Auto fork)
 *  LICENSE:     See LICENSE in the top level directory
 *  FILE:        multiplayer_sa/CMultiplayerSA_PortlandTunnelWater.cpp
 *
 *  Liberty City has road and subway tunnels that run under the sea. GTA SA has a single water
 *  surface (water.dat), so everything below it counts as "in water": players swim inside the
 *  tunnels, cars float and the camera shows the underwater effect.
 *  This hook makes CWaterLevel::GetWaterLevelNoWaves report "no water" for points that are
 *  inside a tunnel or underground station and clearly below the water surface. The sea itself,
 *  boats and swimming at the surface are not changed.
 *
 *****************************************************************************/
#include "StdInc.h"
#include "majorrp_config.h"

#if MAJORRP_TUNNEL_NO_WATER

#define FUNC_GetWaterLevelNoWaves   0x6E8580
#define RETURN_GetWaterLevelNoWaves 0x6E8585

namespace
{
    struct STunnelZone
    {
        float x, y;              // object position
        float c, s;              // cos/sin of the object's heading
        float minX, minY;        // object box in its own axes (1 m margin)
        float maxX, maxY;
        float minZ, maxZ;        // world heights
    };

    const STunnelZone tunnelZones[] = {
// Generated from lc.ipl: Liberty City tunnel and underground station objects that lie below the sea surface.
// {x, y, cos(yaw), sin(yaw), local minX, minY, maxX, maxY, world minZ, maxZ}
    {-452.14f, -672.60f, 1.00000f, 0.00000f, -4.32f, -107.17f, 4.32f, 107.17f, 1.90f, 23.08f},  // undrd_bit_side4
    {-440.81f, -877.60f, 1.00000f, 0.00000f, -11.65f, -99.83f, 11.65f, 99.83f, 1.76f, 23.07f},  // undgd_bit_side3
    {203.52f, 103.27f, 0.70711f, 0.70711f, -7.60f, -14.76f, 17.14f, 14.76f, -16.08f, -8.98f},  // tunl_t2
    {128.78f, 50.40f, -1.00000f, 0.00000f, -48.85f, -29.36f, 48.85f, 29.36f, -16.08f, -8.98f},  // tunl_bend
    {-16.47f, -45.85f, 1.00000f, 0.00000f, -27.06f, -44.22f, 27.01f, 44.33f, -7.03f, 16.28f},  // tunl_206
    {32.52f, 34.12f, 1.00000f, 0.00000f, -49.41f, -13.07f, 49.41f, 13.07f, -16.08f, -8.98f},  // tunl_4
    {-238.65f, 106.33f, 1.00000f, 0.00000f, -49.41f, -13.07f, 49.41f, 13.07f, -16.08f, -8.98f},  // tunl_4
    {72.52f, -195.49f, -0.94552f, 0.32557f, -44.11f, -23.88f, 44.11f, 23.88f, -16.08f, -8.98f},  // tunl_2_bend
    {236.26f, 55.61f, 0.70711f, -0.70711f, -44.11f, -23.88f, 44.11f, 23.88f, -16.08f, -8.98f},  // tunl_2_bend
    {225.11f, -188.87f, -0.32557f, -0.94552f, -44.11f, -23.88f, 44.11f, 23.88f, -16.08f, -8.98f},  // tunl_2_bend
    {256.55f, -63.93f, 0.07846f, -0.99692f, -46.09f, -8.12f, 46.09f, 8.12f, -16.08f, -8.98f},  // tunl_2
    {-57.71f, 47.90f, -0.70711f, 0.70711f, -48.85f, -29.36f, 48.85f, 29.36f, -16.08f, -8.98f},  // tunl_bend
    {-148.42f, 92.55f, 0.70711f, -0.70711f, -48.85f, -29.36f, 48.85f, 29.36f, -16.08f, -8.98f},  // tunl_bend
    {-334.91f, 90.05f, 1.00000f, 0.00000f, -48.85f, -29.36f, 48.85f, 29.36f, -16.08f, -8.98f},  // tunl_bend
    {-413.55f, 50.40f, -1.00000f, 0.00000f, -48.85f, -29.36f, 48.85f, 29.36f, -16.08f, -8.98f},  // tunl_bend
    {-509.81f, 34.12f, 1.00000f, 0.00000f, -49.41f, -13.07f, 49.41f, 13.07f, -16.08f, -8.98f},  // tunl_4
    {22.55f, -125.70f, 1.00000f, 0.00000f, -27.09f, -44.63f, 27.17f, 44.53f, -16.08f, 0.01f},  // tunl_2_cus2
    {251.72f, -1.19f, 1.00000f, 0.00000f, -9.28f, -19.35f, 9.38f, 18.25f, -16.08f, -8.98f},  // tunl_2_cus3
    {-97.03f, -103.10f, 1.00000f, 0.00000f, -19.14f, -35.11f, -0.58f, 33.04f, 2.26f, 31.17f},  // subntrnce_n
    {-102.46f, -142.35f, 1.00000f, 0.00000f, -29.03f, -28.29f, 29.03f, 28.29f, -7.80f, 13.99f},  // subplatform_n
    {258.32f, -131.80f, 1.00000f, 0.00000f, -11.99f, -24.77f, 10.10f, 24.49f, -16.08f, -8.98f},  // tunl_2_cus4
    {150.19f, -223.78f, -0.89879f, -0.43837f, -44.11f, -23.88f, 44.11f, 23.88f, -16.08f, -8.98f},  // tunl_2_bend
    {-73.64f, -171.93f, 1.00000f, 0.00000f, -50.02f, -10.72f, 50.02f, 10.72f, -7.85f, -0.05f},  // subplatform_n2
    {203.52f, 103.27f, 0.70711f, 0.70711f, -49.41f, -11.39f, -3.29f, 14.76f, -16.08f, -8.98f},  // tunl_t2n
    {203.52f, 103.27f, 0.70711f, 0.70711f, 15.14f, -11.39f, 49.41f, 14.76f, -16.08f, -8.98f},  // tunl_t2s
    {-452.54f, -1039.75f, 1.00000f, 0.00000f, -23.39f, -64.32f, 23.39f, 64.32f, -7.61f, 22.93f},  // undergrounds2
    {-148.61f, -1626.59f, 1.00000f, 0.00000f, -29.03f, -28.29f, 29.03f, 28.29f, -2.46f, 19.39f},  // subplatform
    {-490.03f, -1155.02f, 1.00000f, 0.00000f, -21.41f, -52.95f, 21.40f, 52.95f, -7.61f, 22.93f},  // undergrounds1
    {-132.46f, -1662.55f, 0.00000f, 1.00000f, -24.00f, -27.63f, 24.00f, 27.57f, -3.40f, 12.95f},  // comerside_subway
    {-119.79f, -1656.17f, 1.00000f, 0.00000f, -50.02f, -10.72f, 50.02f, 10.72f, -2.46f, 5.35f},  // sbwy_tunl_start2
    {-898.60f, -113.61f, 1.00000f, 0.00000f, -18.12f, -11.13f, 18.38f, 11.25f, -19.88f, 13.75f},  // tunent4
    {-931.19f, -173.30f, 1.00000f, 0.00000f, -15.52f, -15.80f, 13.82f, 18.72f, -26.00f, 13.75f},  // tunent5
    {-600.04f, 47.90f, -0.70711f, 0.70711f, -48.85f, -29.36f, 48.85f, 29.36f, -16.08f, -8.98f},  // tunl_bend
    {-680.82f, 103.27f, 0.70711f, -0.70711f, -16.61f, -14.76f, 17.14f, 14.76f, -16.08f, -8.98f},  // tunl_t4
    {-759.21f, 161.01f, 0.70711f, -0.70711f, -48.85f, -29.36f, 48.85f, 29.36f, -16.08f, -8.98f},  // tunl_bend
    {-848.88f, 158.51f, 1.00000f, 0.00000f, -48.85f, -29.36f, 48.85f, 29.36f, -16.08f, -8.98f},  // tunl_bend
    {-724.59f, 59.12f, 0.70711f, 0.70711f, -49.41f, -13.07f, 49.41f, 13.07f, -16.08f, -8.98f},  // tunl_4
    {-793.05f, -9.34f, 0.70711f, 0.70711f, -49.41f, -13.07f, 49.41f, 13.07f, -16.08f, -8.98f},  // tunl_4
    {-1014.90f, 58.03f, 1.00000f, 0.00000f, -51.15f, -23.53f, 61.71f, 27.90f, -6.43f, 14.69f},  // tunl_4_cus1
    {-925.15f, 106.79f, 1.00000f, 0.00000f, -44.98f, -40.81f, 46.49f, 41.44f, -16.08f, 0.67f},  // tunl_4_cus2
    {-861.52f, -77.81f, 1.00000f, 0.00000f, -43.77f, -43.77f, 43.77f, 43.77f, -25.88f, -8.98f},  // tunl_4_cus3
    {-632.79f, 60.00f, -0.70711f, 0.70711f, 15.14f, -11.39f, 49.41f, 14.76f, -16.08f, -8.98f},  // tunl_t4s
    {-723.71f, 150.92f, -0.70711f, 0.70711f, -49.41f, -11.39f, -14.61f, 14.76f, -16.08f, -8.98f},  // tunl_t4n
    {-1041.37f, -768.30f, 0.00000f, -1.00000f, -29.03f, -54.39f, 29.03f, 28.29f, -9.71f, 12.15f},  // subplatform_sub
    {-1002.12f, -773.73f, 0.00000f, -1.00000f, -18.82f, -33.04f, -0.58f, 33.04f, 1.50f, 29.55f},  // subentrance_sub1
    {-1077.33f, -784.46f, 1.00000f, 0.00000f, -24.00f, -27.63f, 24.00f, 27.57f, -10.63f, 5.72f},  // otherside_subway
    {-909.77f, -128.03f, 1.00000f, 0.00000f, -23.56f, -25.53f, 23.56f, 25.53f, -25.98f, -18.73f},  // tunl_4_cus9
    {-928.50f, -393.57f, 1.00000f, 0.00000f, -28.30f, -46.46f, 37.92f, 48.37f, -13.15f, 7.35f},  // tunl_4_cus15
    {-948.17f, -332.77f, 1.00000f, 0.00000f, -17.54f, -14.43f, 17.54f, 14.43f, -17.43f, -6.04f},  // tunl_4_cus14
    {-956.56f, -284.69f, 1.00000f, 0.00000f, -17.00f, -36.31f, 17.00f, 36.31f, -21.94f, -10.23f},  // tunl_4_cus11
    {-939.97f, -200.97f, 1.00000f, 0.00000f, -32.78f, -49.41f, 32.78f, 49.41f, -26.01f, -14.80f},  // tunl_4_cus10
    {-918.13f, -390.82f, 1.00000f, 0.00000f, -27.09f, -41.43f, 25.88f, 45.62f, -13.17f, 5.92f},  // tunl_4_cus12
    {-1070.95f, -797.12f, 0.00000f, -1.00000f, -49.93f, -10.72f, 49.90f, 10.72f, -9.70f, -1.90f},  // suby_tunl_start
    {-898.03f, -113.16f, 1.00000f, 0.00000f, -18.12f, -11.13f, 18.38f, 11.25f, -27.88f, 5.75f},  // tunent4
    {-931.13f, -172.77f, 1.00000f, 0.00000f, -15.52f, -15.80f, 13.82f, 18.72f, -37.00f, 2.75f},  // tunent5
    {429.72f, 174.57f, 1.00000f, 0.00000f, -10.22f, -36.84f, 10.28f, 18.80f, -16.64f, 14.40f},  // roadtun_entrance
    {606.32f, -462.11f, 0.00000f, -1.00000f, -29.03f, -28.29f, 29.03f, 28.29f, -16.91f, 4.89f},  // indsubway03
    {673.13f, -473.82f, 1.00000f, 0.00000f, -60.31f, -11.06f, 28.66f, 25.04f, -5.76f, 24.56f},  // isubntrnce_b
    {372.14f, 174.79f, 1.00000f, 0.00000f, -49.41f, -13.07f, 49.41f, 13.07f, -16.08f, -8.98f},  // tunlentind_4
    {275.88f, 158.51f, 1.00000f, 0.00000f, -48.85f, -29.36f, 48.85f, 29.36f, -16.08f, -8.98f},  // tunl_bend
    {576.75f, -490.93f, 0.00000f, -1.00000f, -50.02f, -10.72f, 50.02f, 10.72f, -16.97f, -9.17f},  // indy_tunl_start
    {37.97f, -1579.28f, -0.70711f, 0.70711f, -23.40f, -47.16f, 23.41f, 47.14f, -1.44f, 5.88f},  // sbwy_tunl_bend
    {-245.91f, -247.19f, -0.70711f, 0.70711f, -6.75f, -50.83f, 6.75f, 50.83f, -6.83f, 0.49f},  // sbwy_tunl_bit
    {-316.22f, -317.51f, -0.70711f, 0.70711f, -6.75f, -50.83f, 6.75f, 50.83f, -6.83f, 0.49f},  // sbwy_tunl_bit
    {-386.54f, -387.83f, -0.70711f, 0.70711f, -6.75f, -50.83f, 6.75f, 50.83f, -6.83f, 0.49f},  // sbwy_tunl_bit
    {-560.97f, -460.13f, 0.00000f, 1.00000f, -6.75f, -50.83f, 6.75f, 50.83f, -6.83f, 0.49f},  // sbwy_tunl_bit
    {-484.23f, -1387.07f, -1.00000f, 0.00000f, -6.75f, -50.83f, 6.75f, 50.83f, -4.12f, 3.19f},  // sbwy_tunl_bit
    {-412.50f, -1560.15f, -0.70711f, -0.70711f, -6.75f, -50.83f, 6.75f, 50.83f, -4.12f, 3.19f},  // sbwy_tunl_bit
    {53.82f, -1485.77f, 1.00000f, 0.00000f, -6.75f, -50.83f, 6.75f, 50.83f, -1.44f, 5.88f},  // sbwy_tunl_bit
    {53.82f, -1386.33f, 1.00000f, 0.00000f, -6.75f, -50.83f, 6.75f, 50.83f, -1.44f, 5.88f},  // sbwy_tunl_bit
    {53.82f, -1286.88f, 1.00000f, 0.00000f, -6.75f, -50.83f, 6.75f, 50.83f, -1.44f, 5.88f},  // sbwy_tunl_bit
    {53.82f, -1187.44f, 1.00000f, 0.00000f, -6.75f, -50.83f, 6.75f, 50.83f, -1.44f, 5.88f},  // sbwy_tunl_bit
    {53.82f, -1087.99f, 1.00000f, 0.00000f, -6.75f, -50.83f, 6.75f, 50.83f, -1.44f, 5.88f},  // sbwy_tunl_bit
    {196.35f, -843.22f, 0.70711f, -0.70711f, -6.75f, -50.83f, 6.75f, 50.83f, -6.00f, 1.32f},  // sbwy_tunl_bit
    {-24.85f, -1643.48f, 0.00000f, 1.00000f, -23.40f, -47.16f, 23.41f, 47.14f, -1.44f, 5.88f},  // sbwy_tunl_bend
    {71.57f, -994.48f, 0.70711f, -0.70711f, -23.40f, -47.16f, 23.41f, 47.14f, -1.44f, 5.88f},  // sbwy_tunl_bend
    {275.03f, -789.64f, 0.00000f, -1.00000f, -23.40f, -47.16f, 23.41f, 47.14f, -6.00f, 1.32f},  // sbwy_tunl_bend
    {206.30f, -110.68f, 0.00000f, -1.00000f, -23.40f, -47.16f, 23.41f, 47.14f, -6.97f, 0.34f},  // sbwy_tunl_bend
    {120.62f, -148.85f, 0.00000f, 1.00000f, -23.40f, -47.16f, 23.41f, 47.14f, -6.97f, 0.34f},  // sbwy_tunl_bend
    {-168.58f, -192.28f, 0.00000f, -1.00000f, -23.40f, -47.16f, 23.41f, 47.14f, -6.83f, 0.49f},  // sbwy_tunl_bend
    {-465.21f, -441.40f, 0.00000f, 1.00000f, -23.40f, -47.16f, 23.41f, 47.14f, -6.83f, 0.49f},  // sbwy_tunl_bend
    {-502.76f, -1191.93f, -1.00000f, 0.00000f, -23.40f, -47.16f, 23.41f, 47.14f, -8.68f, -1.37f},  // sbwy_tunl_bend
    {-467.41f, -1482.82f, 1.00000f, 0.00000f, -23.40f, -47.16f, 23.41f, 47.14f, -4.12f, 3.19f},  // sbwy_tunl_bend
    {-332.89f, -1615.96f, 0.70711f, 0.70711f, -23.40f, -47.16f, 23.41f, 47.14f, -4.12f, 3.19f},  // sbwy_tunl_bend
    {-484.23f, -1287.65f, 1.00000f, 0.00000f, -6.75f, -50.69f, 6.75f, 50.69f, -8.68f, 2.44f},  // sbwy_tunl_cstm6
    {-243.93f, -1643.91f, 1.00000f, 0.00000f, -46.18f, -16.77f, 46.18f, 16.77f, -4.12f, 4.64f},  // sbwy_tunl_cstm7
    {-183.66f, -1656.82f, 1.00000f, 0.00000f, -16.09f, -7.56f, 16.09f, 7.56f, -1.80f, 5.85f},  // sbwy_tunl_cstm8
    {370.38f, -768.45f, 1.00000f, 0.00000f, -50.32f, -9.05f, 50.32f, 9.05f, -15.75f, 0.44f},  // sbwy_tunl_cstm10
    {127.38f, -914.88f, 1.00000f, 0.00000f, -40.08f, -38.74f, 38.73f, 40.09f, -6.00f, 5.12f},  // sbwy_tunl_cstm9
    {287.08f, -92.26f, 1.00000f, 0.00000f, -35.76f, -7.55f, 35.75f, 7.55f, -8.36f, -0.54f},  // sbwy_tunl_cstm2
    {24.88f, -171.21f, 1.00000f, 0.00000f, -50.61f, -11.44f, 50.71f, 10.21f, -6.97f, 0.97f},  // sbwy_tunl_cstm3
    {492.04f, -747.27f, 0.00000f, 1.00000f, -23.40f, -47.16f, 23.41f, 47.14f, -15.94f, -8.62f},  // sbwy_tunl_bend
    {570.70f, -589.56f, 1.00000f, 0.00000f, -6.75f, -50.83f, 6.75f, 50.83f, -15.94f, -8.62f},  // sbwy_tunl_bit
    {573.22f, -392.30f, 1.00000f, 0.00000f, -6.75f, -50.83f, 6.75f, 50.83f, -15.94f, -8.62f},  // sbwy_tunl_bit
    {501.48f, -219.22f, 0.70711f, 0.70711f, -6.75f, -50.83f, 6.75f, 50.83f, -15.94f, -8.62f},  // sbwy_tunl_bit
    {554.86f, -683.07f, -0.70711f, 0.70711f, -23.40f, -47.16f, 23.41f, 47.14f, -15.94f, -8.62f},  // sbwy_tunl_bend
    {556.40f, -296.54f, -1.00000f, 0.00000f, -23.40f, -47.16f, 23.41f, 47.14f, -15.94f, -8.62f},  // sbwy_tunl_bend
    {365.62f, -107.14f, -0.70711f, -0.70711f, -23.40f, -47.16f, 23.41f, 47.14f, -8.36f, -1.05f},  // sbwy_tunl_bend
    {432.91f, -765.11f, 1.00000f, 0.00000f, -14.21f, -5.71f, 14.21f, 5.71f, -15.94f, -8.46f},  // sbwy_tunl_cstm11
    {438.19f, -155.93f, 1.00000f, 0.00000f, -31.71f, -31.70f, 33.05f, 33.05f, -15.94f, -1.92f},  // sbwy_tunl_cstm1
    {-556.33f, -1113.26f, -0.70711f, -0.70711f, -6.75f, -50.83f, 6.75f, 50.83f, -8.68f, -1.37f},  // sbwy_tunl_bit
    {-759.86f, -460.13f, 0.00000f, 1.00000f, -6.75f, -50.83f, 6.75f, 50.83f, -6.83f, 0.49f},  // sbwy_tunl_bit
    {-859.30f, -460.13f, 0.00000f, 1.00000f, -6.75f, -50.83f, 6.75f, 50.83f, -6.83f, 0.49f},  // sbwy_tunl_bit
    {-1003.35f, -969.38f, -0.70711f, -0.70711f, -6.75f, -50.83f, 6.75f, 50.83f, -8.68f, -1.37f},  // sbwy_tunl_bit
    {-830.24f, -1041.04f, 0.00000f, -1.00000f, -6.75f, -50.83f, 6.75f, 50.83f, -8.68f, -1.37f},  // sbwy_tunl_bit
    {-730.79f, -1041.04f, 0.00000f, -1.00000f, -6.75f, -50.83f, 6.75f, 50.83f, -8.68f, -1.37f},  // sbwy_tunl_bit
    {-660.41f, -460.13f, 0.00000f, 1.00000f, -6.75f, -50.83f, 6.75f, 50.83f, -6.83f, 0.49f},  // sbwy_tunl_bit
    {-955.06f, -476.94f, 0.00000f, -1.00000f, -23.40f, -47.16f, 23.41f, 47.14f, -6.83f, 0.49f},  // sbwy_tunl_bend
    {-1053.30f, -572.81f, 0.70711f, -0.70711f, -23.40f, -47.16f, 23.41f, 47.14f, -6.83f, 0.49f},  // sbwy_tunl_bend
    {-1058.27f, -892.05f, 1.00000f, 0.00000f, -23.40f, -47.16f, 23.41f, 47.14f, -8.68f, -1.37f},  // sbwy_tunl_bend
    {-923.75f, -1025.19f, 0.70711f, 0.70711f, -23.40f, -47.16f, 23.41f, 47.14f, -8.68f, -1.37f},  // sbwy_tunl_bend
    {-637.28f, -1058.79f, -0.70711f, -0.70711f, -23.40f, -47.16f, 23.41f, 47.14f, -8.68f, -1.37f},  // sbwy_tunl_bend
    {-1072.57f, -698.48f, -1.00000f, 0.00000f, -6.75f, -50.83f, 6.75f, 50.83f, -8.68f, -1.37f},  // sbwy_tunl_bit
    {-1015.61f, -511.86f, 1.00000f, 0.00000f, -21.96f, -20.09f, 21.96f, 20.09f, -6.83f, 0.49f},  // sbwy_tunl_cstm4
    {-1071.81f, -632.68f, 1.00000f, 0.00000f, -7.34f, -17.08f, 7.34f, 17.08f, -8.68f, -0.39f},  // sbwy_tunl_cstm5
    };

    bool IsInsideTunnelZone(float x, float y, float z)
    {
        for (const STunnelZone& zone : tunnelZones)
        {
            if (z < zone.minZ || z > zone.maxZ)
                continue;
            const float dx = x - zone.x;
            const float dy = y - zone.y;
            const float lx = dx * zone.c + dy * zone.s;
            const float ly = -dx * zone.s + dy * zone.c;
            if (lx >= zone.minX && lx <= zone.maxX && ly >= zone.minY && ly <= zone.maxY)
                return true;
        }
        return false;
    }

    // bool CWaterLevel::GetWaterLevelNoWaves(float x, float y, float z, float* pLevel, float* pUnk1, float* pUnk2)
    using GetWaterLevelNoWaves_t = bool(__cdecl*)(float, float, float, float*, float*, float*);

    // Runs the 5 original bytes we overwrote (push ecx; fld dword ptr [esp+8]) and continues in GTA
    void __declspec(naked) GetWaterLevelNoWaves_Original()
    {
        MTA_VERIFY_HOOK_LOCAL_SIZE;

        // clang-format off
        __asm
        {
            push    ecx
            fld     dword ptr [esp+8]
            mov     eax, RETURN_GetWaterLevelNoWaves
            jmp     eax
        }
        // clang-format on
    }

    bool __cdecl HOOK_GetWaterLevelNoWaves(float x, float y, float z, float* pLevel, float* pUnk1, float* pUnk2)
    {
        const bool bWater = reinterpret_cast<GetWaterLevelNoWaves_t>(&GetWaterLevelNoWaves_Original)(x, y, z, pLevel, pUnk1, pUnk2);
        // Only well below the surface: boats and swimmers at the surface keep normal water.
        if (bWater && pLevel && z < *pLevel - 1.0f && IsInsideTunnelZone(x, y, z))
            return false;
        return bWater;
    }
}            // namespace

void CMultiplayerSA::InitHooks_PortlandTunnelWater()
{
    HookInstall(FUNC_GetWaterLevelNoWaves, (DWORD)HOOK_GetWaterLevelNoWaves, 5);
}

#else

void CMultiplayerSA::InitHooks_PortlandTunnelWater()
{
}

#endif
