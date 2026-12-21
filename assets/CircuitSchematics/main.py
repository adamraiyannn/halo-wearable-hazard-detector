import schemdraw
import schemdraw.elements as elm


def draw_wired_system():
  with schemdraw.Drawing() as d:
    d.config(unit=2.0)

    # ============================================================
    # Helpers
    # ============================================================
    def Pin(label, pin, side, anchor):
      try:
        return elm.IcPin(name=label, pin=pin, side=side, anchorname=anchor)
      except TypeError:
        return elm.IcPin(name=anchor, pin=pin, side=side)

    def A(component, anchor):
      return component.absanchors[anchor]

    def route(points, color='black'):
      for i in range(len(points) - 1):
        d.add(elm.Line().at(points[i]).to(points[i + 1]).color(color))

    def stub_left(point, length=0.5, color='gray'):
      route([point, (float(point[0]) - length, float(point[1]))], color=color)

    # ============================================================
    # CUSTOMIZABLE ROUTING CONSTANTS
    # ============================================================

    # 1. Component Positions (X, Y)
    POS_CP2102 = (0, 0)
    POS_LS241 = (7.5, 0)
    POS_RPI = (7, -14)

    POS_AX12_1 = (14.5, 4.05)  # Top Motor
    POS_AX12_2 = (14.5, -5)  # Bottom Motor
    POS_BAT = (14.5, -14)
    POS_CAM = (0, -14)

    # 2. Horizontal Lanes (Y-axis)
    LANE_Y_TOP_CTRL = -0.5  # Control wire (GPIO17) crossing over the top
    LANE_Y_GND_BUS = -15.5  # Main horizontal ground bus between rows
    LANE_Y_RIBBON = -15  # Ribbon cable routing below the Raspberry Pi

    # 3. Ground Bus Limits (X-axis length)
    GND_BUS_START_X = -1.5
    GND_BUS_END_X = 12.5

    # 4. Vertical Lanes - GAP 1 (Between Left & Middle components)
    LANE_X_CTRL_UP = 6.0  # GPIO17 line going UP
    LANE_X_TX = 4.0  # CP2102 TXD -> 74LS241 1A1
    LANE_X_RX = 4.0  # 74LS241 2Y1 -> CP2102 RXD

    # 5. Vertical Lanes - GAP 2 (Between Middle & Right components)
    LANE_X_5V_PWR = 11.5  # RPi 5V going UP to 74LS241
    LANE_X_AX_DATA = 11.5  # 74LS241 Data going to AX-12+
    LANE_X_CTRL_DOWN = 11  # GPIO17 line coming DOWN to 2G
    LANE_X_11V_PWR = 13.5  # LiPo 11.1V going UP to AX-12+

    # 6. Vertical Ground Drop Lanes (Absolute X-Coordinates)
    GND_X_CP_L = -1.5
    GND_X_CP_R = 5.0
    GND_X_LS = 5.0
    GND_X_RPI = 5.0
    GND_X_BAT = 12.5
    GND_X_AX = 12.5

    # 7. Daisy Chain Lanes (Right side of Motors)
    LANE_X_DAISY_GND = 18
    LANE_X_DAISY_VDD = 18.5
    LANE_X_DAISY_DATA = 19

    # ============================================================
    # 1. Component Placements (Aligned Grid)
    # ============================================================

    # --- TOP ROW ---
    cp2102 = elm.Ic(pins=[
      Pin('VIO', 'VCCIO', 'left', 'CP_VIO'), Pin('GND', 'GND', 'left', 'CP_GND_L'),
      Pin('RTS', 'RTS', 'left', 'CP_RTS'), Pin('CTS', 'CTS', 'left', 'CP_CTS'),
      Pin('TXD', 'TXD', 'right', 'CP_TXD'), Pin('RXD', 'RXD', 'right', 'CP_RXD'),
      Pin('SUS', 'SUS', 'right', 'CP_SUS'), Pin('nSUS', '!SUS', 'right', 'CP_nSUS'),
      Pin('RST', 'RST', 'right', 'CP_RST'), Pin('GND', 'GND', 'right', 'CP_GND_R'),
      Pin('DSR', 'DSR', 'right', 'CP_DSR'), Pin('DTR', 'DTR', 'right', 'CP_DTR'),
      Pin('DCD', 'DCD', 'right', 'CP_DCD'), Pin('RI', 'RI', 'right', 'CP_RI'),
    ], w=5).label('CP2102', loc='top')
    d.add(cp2102.at(POS_CP2102))

    ls241 = elm.Ic(pins=[
      Pin('1G', '1', 'left', 'LS_1G'), Pin('1A1', '2', 'left', 'LS_1A1'),
      Pin('2Y4', '3', 'left', 'LS_2Y4'), Pin('1A2', '4', 'left', 'LS_1A2'),
      Pin('2Y3', '5', 'left', 'LS_2Y3'), Pin('1A3', '6', 'left', 'LS_1A3'),
      Pin('2Y2', '7', 'left', 'LS_2Y2'), Pin('1A4', '8', 'left', 'LS_1A4'),
      Pin('2Y1', '9', 'left', 'LS_2Y1'), Pin('GND', '10', 'left', 'LS_GND'),
      Pin('VCC', '20', 'right', 'LS_VCC'), Pin('2G', '19', 'right', 'LS_2G'),
      Pin('1Y1', '18', 'right', 'LS_1Y1'), Pin('2A4', '17', 'right', 'LS_2A4'),
      Pin('1Y2', '16', 'right', 'LS_1Y2'), Pin('2A3', '15', 'right', 'LS_2A3'),
      Pin('1Y3', '14', 'right', 'LS_1Y3'), Pin('2A2', '13', 'right', 'LS_2A2'),
      Pin('1Y4', '12', 'right', 'LS_1Y4'), Pin('2A1', '11', 'right', 'LS_2A1'),
    ], w=5).label('74LS241', loc='top')
    d.add(ls241.at(POS_LS241))

    # Motor 1 (Top) - Standard Numbering 1-2-3 (Top to Bottom)
    ax12_1 = elm.Ic(pins=[
      Pin('GND', '1', 'left', 'AX1_GND_L'), Pin('VDD', '2', 'left', 'AX1_VDD_L'),
      Pin('DATA', '3', 'left', 'AX1_DATA_L'),
      Pin('GND', '1', 'right', 'AX1_GND_R'), Pin('VDD', '2', 'right', 'AX1_VDD_R'),
      Pin('DATA', '3', 'right', 'AX1_DATA_R')
    ], w=3).label('AX-12+ (1)', loc='top')
    d.add(ax12_1.at(POS_AX12_1))

    # Motor 2 (Bottom) - Flipped Numbering 3-2-1 (Top to Bottom), Label at Top
    ax12_2 = elm.Ic(pins=[
      Pin('DATA', '3', 'left', 'AX2_DATA_L'), Pin('VDD', '2', 'left', 'AX2_VDD_L'),
      Pin('GND', '1', 'left', 'AX2_GND_L'),
      Pin('DATA', '3', 'right', 'AX2_DATA_R'), Pin('VDD', '2', 'right', 'AX2_VDD_R'),
      Pin('GND', '1', 'right', 'AX2_GND_R')
    ], w=3).label('AX-12+ (2)', loc='top')
    d.add(ax12_2.at(POS_AX12_2))

    # --- BOTTOM ROW ---
    cam = elm.Ic(pins=[
      Pin('', 'CSI', 'bottom', 'CAM_CSI')
    ], w=4, h=3).label('OV5647', loc='top')
    d.add(cam.at(POS_CAM))

    rpi_odd = ['3V3', 'GPIO2', 'GPIO3', 'GPIO4', 'GND', 'GPIO17', 'GPIO27', 'GPIO22', '3V3', 'GPIO10', 'GPIO9',
               'GPIO11', 'GND', 'GPIO0', 'GPIO5', 'GPIO6', 'GPIO13', 'GPIO19', 'GPIO26', 'GND']
    rpi_even = ['5V', '5V', 'GND', 'GPIO14', 'GPIO15', 'GPIO18', 'GND', 'GPIO23', 'GPIO24', 'GND', 'GPIO25', 'GPIO8',
                'GPIO7', 'GPIO1', 'GND', 'GPIO12', 'GND', 'GPIO16', 'GPIO20', 'GPIO21']
    rpi_pins = [Pin(label, str(i * 2 + 1), 'left', f'RPI_{i * 2 + 1}') for i, label in enumerate(rpi_odd)]
    rpi_pins += [Pin(label, str(i * 2 + 2), 'right', f'RPI_{i * 2 + 2}') for i, label in enumerate(rpi_even)]

    # Add the CSI pin to the BOTTOM of the Raspberry Pi
    rpi_pins.append(Pin('', 'CSI', 'bottom', 'RPI_CSI'))

    rpi = elm.Ic(pins=rpi_pins, w=7).label('Raspberry Pi', loc='top')
    d.add(rpi.at(POS_RPI))

    battery = elm.Ic(pins=[
      Pin('GND', '-', 'left', 'BAT_GND'),
      Pin('+11.1V', '+', 'left', 'BAT_11V'),
    ], w=4).label('LiPo Battery', loc='top')
    d.add(battery.at(POS_BAT))

    # ============================================================
    # 2. WIRING & ROUTING
    # ============================================================
    def Y(anchor):
      return float(anchor[1])

    def X(anchor):
      return float(anchor[0])

    # ------------------------------------------------------------
    # UART TX/RX
    # ------------------------------------------------------------
    cp_txd, ls_1a1 = A(cp2102, 'CP_TXD'), A(ls241, 'LS_1A1')
    route([cp_txd, (LANE_X_TX, Y(cp_txd)), (LANE_X_TX, Y(ls_1a1)), ls_1a1], color='blue')

    ls_2y1, cp_rxd = A(ls241, 'LS_2Y1'), A(cp2102, 'CP_RXD')
    route([ls_2y1, (LANE_X_RX, Y(ls_2y1)), (LANE_X_RX, Y(cp_rxd)), cp_rxd], color='blue')

    # ------------------------------------------------------------
    # AX-12 DATA (Main connection to Motor 1 Left)
    # ------------------------------------------------------------
    ls_1y1 = A(ls241, 'LS_1Y1')
    ls_2a1 = A(ls241, 'LS_2A1')
    ax1_data = A(ax12_1, 'AX1_DATA_L')

    # Route 1Y1 to the main vertical lane, down to 2A1, and connect 2A1
    route([
      ls_1y1,
      (LANE_X_AX_DATA, Y(ls_1y1)),
      (LANE_X_AX_DATA, Y(ls_2a1)),
      ls_2a1
    ], color='green')

    # Continue down the same vertical lane to the AX-12 (1) left data pin
    route([
      (LANE_X_AX_DATA, Y(ls_2a1)),
      (LANE_X_AX_DATA, Y(ax1_data)),
      ax1_data
    ], color='green')

    # ------------------------------------------------------------
    # AX-12 DAISY CHAIN (Motor 1 Right -> Motor 2 Right)
    # ------------------------------------------------------------
    # GND Loop
    route([
      A(ax12_1, 'AX1_GND_R'),
      (LANE_X_DAISY_GND, Y(A(ax12_1, 'AX1_GND_R'))),
      (LANE_X_DAISY_GND, Y(A(ax12_2, 'AX2_GND_R'))),
      A(ax12_2, 'AX2_GND_R')
    ], color='black')

    # VDD Loop
    route([
      A(ax12_1, 'AX1_VDD_R'),
      (LANE_X_DAISY_VDD, Y(A(ax12_1, 'AX1_VDD_R'))),
      (LANE_X_DAISY_VDD, Y(A(ax12_2, 'AX2_VDD_R'))),
      A(ax12_2, 'AX2_VDD_R')
    ], color='red')

    # DATA Loop
    route([
      A(ax12_1, 'AX1_DATA_R'),
      (LANE_X_DAISY_DATA, Y(A(ax12_1, 'AX1_DATA_R'))),
      (LANE_X_DAISY_DATA, Y(A(ax12_2, 'AX2_DATA_R'))),
      A(ax12_2, 'AX2_DATA_R')
    ], color='green')

    # ------------------------------------------------------------
    # Direction Control
    # ------------------------------------------------------------
    rpi_11 = A(rpi, 'RPI_11')
    ls_1g, ls_2g = A(ls241, 'LS_1G'), A(ls241, 'LS_2G')

    # To 1G (Left side of LS241)
    route([rpi_11, (LANE_X_CTRL_UP, Y(rpi_11)), (LANE_X_CTRL_UP, Y(ls_1g)), ls_1g], color='purple')

    # To 2G (Over the top to the right side of LS241)
    route([
      (LANE_X_CTRL_UP, Y(ls_1g)),
      (LANE_X_CTRL_UP, LANE_Y_TOP_CTRL),
      (LANE_X_CTRL_DOWN, LANE_Y_TOP_CTRL),
      (LANE_X_CTRL_DOWN, Y(ls_2g)),
      ls_2g
    ], color='purple')

    # ------------------------------------------------------------
    # Camera CSI Ribbon (Dynamic U-Shape)
    # ------------------------------------------------------------
    rpi_csi, cam_csi = A(rpi, 'RPI_CSI'), A(cam, 'CAM_CSI')
    route([
      rpi_csi,
      (X(rpi_csi), LANE_Y_RIBBON),  # Drop straight down from RPi
      (X(cam_csi), LANE_Y_RIBBON),  # Move horizontally exactly to the Camera's X
      cam_csi  # Go straight up into the Camera
    ], color='orange')

    # ------------------------------------------------------------
    # Power Lines
    # ------------------------------------------------------------
    bat_11v, ax1_vdd = A(battery, 'BAT_11V'), A(ax12_1, 'AX1_VDD_L')
    route([bat_11v, (LANE_X_11V_PWR, Y(bat_11v)), (LANE_X_11V_PWR, Y(ax1_vdd)), ax1_vdd], color='red')

    rpi_2, ls_vcc = A(rpi, 'RPI_2'), A(ls241, 'LS_VCC')
    route([rpi_2, (LANE_X_5V_PWR, Y(rpi_2)), (LANE_X_5V_PWR, Y(ls_vcc)), ls_vcc], color='red')

    # ------------------------------------------------------------
    # Centralized Ground Spine
    # ------------------------------------------------------------
    # Draw the main horizontal bus
    route([(GND_BUS_START_X, LANE_Y_GND_BUS), (GND_BUS_END_X, LANE_Y_GND_BUS)], color='black')

    # Helper function to drop a line precisely onto the bus
    def gnd_drop(pin_anchor, drop_x):
      pin_pt = A(pin_anchor[0], pin_anchor[1])
      route([
        pin_pt,
        (drop_x, Y(pin_pt)),
        (drop_x, LANE_Y_GND_BUS)
      ], color='black')

    # Execute perfectly vertical ground drops
    gnd_drop((cp2102, 'CP_GND_L'), GND_X_CP_L)
    gnd_drop((cp2102, 'CP_GND_R'), GND_X_CP_R)
    gnd_drop((ls241, 'LS_GND'), GND_X_LS)
    gnd_drop((rpi, 'RPI_9'), GND_X_RPI)
    gnd_drop((battery, 'BAT_GND'), GND_X_BAT)
    gnd_drop((ax12_1, 'AX1_GND_L'), GND_X_AX)  # Drop Motor 1 Left only (Motor 2 is linked through daisy chain)

    # ============================================================
    # Save Output
    # ============================================================
    d.save('customizable_wired_circuit.svg')
    print('Success! Created customizable_wired_circuit.svg')


if __name__ == '__main__':
  draw_wired_system()