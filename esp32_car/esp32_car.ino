#include <micro_ros_arduino.h>

#include <stdio.h>
#include <rcl/rcl.h>
#include <rcl/error_handling.h>
#include <rclc/rclc.h>
#include <rclc/executor.h>

#include <geometry_msgs/msg/twist.h>

#define LED_PIN 2 // Built-in LED on most ESP32 boards

// Motor A (Left Motor)
#define ENA 14
#define IN1 27
#define IN2 26

// Motor B (Right Motor)
#define IN3 25
#define IN4 33
#define ENB 32

// PWM settings
const int freq = 5000;
const int resolution = 8; // 8-bit resolution (0-255)
const int pwmChannelA = 0;
const int pwmChannelB = 1;

rcl_subscription_t subscriber;
geometry_msgs__msg__Twist msg;
rclc_executor_t executor;
rclc_support_t support;
rcl_allocator_t allocator;
rcl_node_t node;

#define RCCHECK(fn) { rcl_ret_t temp_rc = fn; if((temp_rc != RCL_RET_OK)){error_loop();}}
#define RCSOFTCHECK(fn) { rcl_ret_t temp_rc = fn; if((temp_rc != RCL_RET_OK)){}}

void error_loop(){
  while(1){
    digitalWrite(LED_PIN, !digitalRead(LED_PIN));
    delay(100);
  }
}

// Function to control individual motor speed and direction
void setMotorSpeed(int pwmA, int pwmB) {
  // Motor A (Left)
  if (pwmA > 0) {
    digitalWrite(IN1, HIGH);
    digitalWrite(IN2, LOW);
  } else if (pwmA < 0) {
    digitalWrite(IN1, LOW);
    digitalWrite(IN2, HIGH);
    pwmA = -pwmA;
  } else {
    digitalWrite(IN1, LOW);
    digitalWrite(IN2, LOW);
  }
  ledcWrite(pwmChannelA, pwmA); // Apply PWM

  // Motor B (Right)
  if (pwmB > 0) {
    digitalWrite(IN3, HIGH);
    digitalWrite(IN4, LOW);
  } else if (pwmB < 0) {
    digitalWrite(IN3, LOW);
    digitalWrite(IN4, HIGH);
    pwmB = -pwmB;
  } else {
    digitalWrite(IN3, LOW);
    digitalWrite(IN4, LOW);
  }
  ledcWrite(pwmChannelB, pwmB); // Apply PWM
}

// Subscription callback
void subscription_callback(const void * msgin)
{  
  const geometry_msgs__msg__Twist * msg = (const geometry_msgs__msg__Twist *)msgin;
  
  float linear_x = msg->linear.x;
  float angular_z = msg->angular.z;

  // Differential drive kinematics
  // v_left = v - omega * (L / 2)
  // v_right = v + omega * (L / 2)
  // We simply scale linear and angular mapping to PWM (0-255)
  // You might need to adjust the multipliers based on your motor specs
  
  float max_vel = 1.0; // Assuming typical teleop output ranges around -1.0 to 1.0
  int pwm_scale = 255;
  
  float left_speed = (linear_x - angular_z);
  float right_speed = (linear_x + angular_z);

  // Normalize and scale to PWM limits
  int pwm_left = constrain(left_speed * pwm_scale, -255, 255);
  int pwm_right = constrain(right_speed * pwm_scale, -255, 255);

  setMotorSpeed(pwm_left, pwm_right);
}

void setup() {
  set_microros_transports();
  // If using Wi-Fi:
  // set_microros_wifi_transports("WIFI_SSID", "WIFI_PASSWORD", "192.168.x.x", 8888);
  
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, HIGH);  

  // Initialize motor control pins
  pinMode(IN1, OUTPUT);
  pinMode(IN2, OUTPUT);
  pinMode(IN3, OUTPUT);
  pinMode(IN4, OUTPUT);
  
  // Configure LEDC PWM (ESP32 specific)
  ledcSetup(pwmChannelA, freq, resolution);
  ledcSetup(pwmChannelB, freq, resolution);
  ledcAttachPin(ENA, pwmChannelA);
  ledcAttachPin(ENB, pwmChannelB);

  setMotorSpeed(0, 0); // Start stopped

  allocator = rcl_get_default_allocator();

  // Create init_options
  RCCHECK(rclc_support_init(&support, 0, NULL, &allocator));

  // Create node
  RCCHECK(rclc_node_init_default(&node, "esp32_car_node", "", &support));

  // Create subscriber for cmd_vel
  RCCHECK(rclc_subscription_init_default(
    &subscriber,
    &node,
    ROSIDL_GET_MSG_TYPE_SUPPORT(geometry_msgs, msg, Twist),
    "/cmd_vel"));

  // Create executor
  RCCHECK(rclc_executor_init(&executor, &support.context, 1, &allocator));
  RCCHECK(rclc_executor_add_subscription(&executor, &subscriber, &msg, &subscription_callback, ON_NEW_DATA));
}

void loop() {
  delay(10);
  RCCHECK(rclc_executor_spin_some(&executor, RCL_MS_TO_NS(100)));
}
