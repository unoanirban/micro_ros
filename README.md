# micro_ros — ESP32 Differential-Drive Car

A ROS 2 Humble + **micro-ROS** workspace for controlling a two-motor differential-drive ESP32 robot car over `/cmd_vel` (`geometry_msgs/msg/Twist`).

It pairs an Arduino-based ESP32 firmware sketch (`esp32_car/esp32_car.ino`) with the host-side **micro-ROS Agent** (`micro_ros_agent`) and message definitions (`micro_ros_msgs`).

## Architecture

```mermaid
flowchart LR
    Teleop["ROS 2 Teleop / Publisher<br/>(/cmd_vel - Twist)"] --> Agent["micro-ROS Agent<br/>(Host PC)"]
    Agent <-->|"Serial (default) or Wi-Fi UDP"| ESP32["ESP32<br/>(esp32_car_node)"]
    ESP32 -->|"PWM + Direction"| Driver["Dual H-Bridge<br/>Motor Driver"]
    Driver --> Left["Left Motor (A)"]
    Driver --> Right["Right Motor (B)"]
```

## Project Structure

```text
micro_ros/
├── esp32_car/
│   └── esp32_car.ino        # ESP32 micro-ROS firmware subscribing to /cmd_vel
├── src/
│   ├── micro-ROS-Agent/     # micro_ros_agent package (humble branch, v3.0.6)
│   └── micro_ros_msgs/      # micro_ros_msgs package (humble branch, v3.0.1)
├── build/                   # Existing colcon build output (see rebuild note below)
├── install/                 # Existing colcon symlink-install output
├── log/                     # Existing colcon build logs
└── LICENSE                  # MIT License
```

## Hardware & Pinout

The firmware drives two DC motors via a dual H-bridge motor driver (e.g., L298N) using ESP32 LEDC PWM (`5000 Hz`, `8-bit` resolution, duty cycle `0–255`).

| Component | Signal | ESP32 GPIO | Details |
| :--- | :--- | :---: | :--- |
| Left Motor (Motor A) | `ENA` | `14` | PWM channel `0` |
| Left Motor (Motor A) | `IN1` | `27` | Direction control |
| Left Motor (Motor A) | `IN2` | `26` | Direction control |
| Right Motor (Motor B) | `ENB` | `32` | PWM channel `1` |
| Right Motor (Motor B) | `IN3` | `25` | Direction control |
| Right Motor (Motor B) | `IN4` | `33` | Direction control |
| Status LED | `LED_PIN` | `2` | Built-in LED (solid `HIGH` when initialized; blinks every `100 ms` on error) |

## Prerequisites

### Host PC
- Ubuntu 22.04 with **ROS 2 Humble** installed
- `colcon` build tools (`python3-colcon-common-extensions`)
- (Optional) `ros-humble-teleop-twist-keyboard` for keyboard driving

### Microcontroller
- ESP32 development board
- Arduino IDE with the **ESP32 board package (v2.x)** installed
  - Note: `esp32_car.ino` uses `ledcSetup()` and `ledcAttachPin()`, which belong to the ESP32 Arduino core v2.x LEDC API.
- [`micro_ros_arduino`](https://github.com/micro-ROS/micro_ros_arduino) library (matching ROS 2 **Humble**)

## Building the micro-ROS Agent Workspace

Source ROS 2 Humble and build the workspace from the repository root:

```bash
source /opt/ros/humble/setup.bash
colcon build --symlink-install
source install/setup.bash
```

> **Note:** Pre-existing `build/`, `install/`, and `log/` directories from a previous symlink-install build are present in this repository. If you cloned the repo into a different path, remove them first so CMake and symlinks point to your local directory:
> ```bash
> rm -rf build install log
> colcon build --symlink-install
> source install/setup.bash
> ```

## Flashing the ESP32 Firmware

1. Open `esp32_car/esp32_car.ino` in the Arduino IDE.
2. Select your ESP32 board and serial port.
3. Choose the transport mode:
   - **Serial (default):** Already active via `set_microros_transports()`.
   - **Wi-Fi (UDP, optional):** Replace `set_microros_transports();` with the commented line in `setup()` and fill in your network credentials and host IP:
     ```cpp
     set_microros_wifi_transports("WIFI_SSID", "WIFI_PASSWORD", "192.168.x.x", 8888);
     ```
4. Compile and upload the sketch to the ESP32.

## Running & Controlling the Car

### 1. Start the micro-ROS Agent

With your workspace sourced (`source /opt/ros/humble/setup.bash && source install/setup.bash`):

- **Serial transport** (adjust `/dev/ttyUSB0` to match your ESP32 port):
  ```bash
  ros2 run micro_ros_agent micro_ros_agent serial --dev /dev/ttyUSB0
  ```
- **Wi-Fi UDP transport** (if enabled in `esp32_car.ino`):
  ```bash
  ros2 run micro_ros_agent micro_ros_agent udp4 --port 8888
  ```

Press the ESP32 reset button after the agent starts so `esp32_car_node` connects cleanly. If the built-in LED starts blinking rapidly (`100 ms` toggle), an `rcl`/`rclc` call failed (commonly because the agent was unreachable).

### 2. Verify the Node and Topic

In a new sourced terminal:

```bash
ros2 node list
# Expected: /esp32_car_node

ros2 topic list
# Expected to include: /cmd_vel
```

### 3. Send Velocity Commands

Using keyboard teleoperation:

```bash
ros2 run teleop_twist_keyboard teleop_twist_keyboard
```

Or publish a test command directly:

```bash
# Move forward
ros2 topic pub --once /cmd_vel geometry_msgs/msg/Twist "{linear: {x: 0.6}, angular: {z: 0.0}}"

# Stop
ros2 topic pub --once /cmd_vel geometry_msgs/msg/Twist "{linear: {x: 0.0}, angular: {z: 0.0}}"
```

## Kinematics & Behavior

When a `geometry_msgs/msg/Twist` message arrives on `/cmd_vel`, the firmware computes motor commands as:

```text
left_speed  = linear.x - angular.z
right_speed = linear.x + angular.z

pwm_left  = constrain(left_speed  * 255, -255, 255)
pwm_right = constrain(right_speed * 255, -255, 255)
```

- Positive values drive the motor forward (`IN1/IN3 = HIGH`, `IN2/IN4 = LOW`).
- Negative values reverse the motor (`IN1/IN3 = LOW`, `IN2/IN4 = HIGH`).
- Zero sets both direction pins `LOW` (coast stop).
- `pwm_scale` (`255`) assumes velocity inputs roughly in the `[-1.0, 1.0]` range; adjust it in `subscription_callback()` to match your motors and teleop speeds.

## License

- This repository is licensed under the **MIT License** — see [LICENSE](LICENSE).
- The included upstream packages under `src/micro-ROS-Agent` and `src/micro_ros_msgs` are licensed under the **Apache License 2.0** (see their respective `LICENSE` files).
