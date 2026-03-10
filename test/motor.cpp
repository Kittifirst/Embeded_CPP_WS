#include <Arduino.h>
#include <micro_ros_platformio.h>
#include <stdio.h>

#include <rcl/rcl.h>
#include <rclc/rclc.h>
#include <rclc/executor.h>
#include <rmw_microros/rmw_microros.h>

// Message types
#include <std_msgs/msg/int32.h>
#include <geometry_msgs/msg/twist.h> // เปลี่ยนเป็น Twist

// Library มอเตอร์และเอนโค้ดเดอร์ของคุณ
#include <motor.h>
#include <esp32_Encoder.h> 
#include <config.h>
#include <esp32_hardware.cpp>

#define EXECUTE_EVERY_N_MS(MS, X)          \
do {                                       \
    static volatile int64_t init = -1;     \
    if (init == -1) init = uxr_millis();   \
    if (uxr_millis() - init > MS) {        \
        X;                                 \
        init = uxr_millis();               \
    }                                      \
} while (0)



// ===== micro-ROS Entities =====
rclc_support_t support;
rcl_node_t node;
rcl_allocator_t allocator;
rclc_executor_t executor;
rcl_init_options_t init_options;

rcl_subscription_t cmd_sub;
rcl_publisher_t enc_pub;

geometry_msgs__msg__Twist cmd_msg; // เปลี่ยนประเภท message
std_msgs__msg__Int32 enc_msg;

enum states { WAITING_AGENT, AGENT_AVAILABLE, AGENT_CONNECTED, AGENT_DISCONNECTED } state;

// ===== Hardware Objects =====
Controller motor(Controller::Drive2pin, PWM_FREQUENCY, PWM_BITS, MOTOR_INV, MOTOR_BRAKE, MOTOR_PWM, MOTOR_IN_A, MOTOR_IN_B);
esp32_Encoder encoder(MOTOR_ENCODER_PIN_A, MOTOR_ENCODER_PIN_B, ENCODER_PULSES_PER_REVOLUTION, MOTOR_ENCODER_INV, MOTOR_ENCODER_RATIO, WHEEL_DIAMETER);

// ===== Callback รับค่า Twist =====
void cmd_vel_callback(const void *msgin) {
    const geometry_msgs__msg__Twist * msg = (const geometry_msgs__msg__Twist *)msgin;
    int val = (int)msg->linear.x; // รับมา 1023

    if (val > 0) {
        // หมุนไปข้างหน้า
        analogWrite(MOTOR_IN_B, 0);
        analogWrite(MOTOR_IN_A, abs(val)); 
    } else if (val < 0) {
        // หมุนถอยหลัง
        analogWrite(MOTOR_IN_A, 0);
        analogWrite(MOTOR_IN_B, abs(val));
    } else {
        // หยุด
        analogWrite(MOTOR_IN_A, 0);
        analogWrite(MOTOR_IN_B, 0);
    }
}

bool createEntities() {
    allocator = rcl_get_default_allocator();
    init_options = rcl_get_zero_initialized_init_options();
    if (rcl_init_options_init(&init_options, allocator) != RCL_RET_OK) return false;
    rcl_init_options_set_domain_id(&init_options, ROS_DOMAIN_ID);

    if (rclc_support_init_with_options(&support, 0, NULL, &init_options, &allocator) != RCL_RET_OK) return false;
    if (rclc_node_init_default(&node, "single_motor_twist_node", "", &support) != RCL_RET_OK) return false;

    // Publishers
    if (rclc_publisher_init_default(&enc_pub, &node, ROSIDL_GET_MSG_TYPE_SUPPORT(std_msgs, msg, Int32), "/embed/encoder_ticks") != RCL_RET_OK) return false;
    
    // Subscription (เปลี่ยน Type Support เป็น Twist)
    if (rclc_subscription_init_default(&cmd_sub, &node, ROSIDL_GET_MSG_TYPE_SUPPORT(geometry_msgs, msg, Twist), "/embed/cmd_move") != RCL_RET_OK) return false;

    if (rclc_executor_init(&executor, &support.context, 1, &allocator) != RCL_RET_OK) return false;
    if (rclc_executor_add_subscription(&executor, &cmd_sub, &cmd_msg, &cmd_vel_callback, ON_NEW_DATA) != RCL_RET_OK) return false;

    return true;
}

void destroyEntities() {
    rmw_context_t * rmw_context = rcl_context_get_rmw_context(&support.context);
    (void) rmw_uros_set_context_entity_destroy_session_timeout(rmw_context, 0);

    rcl_publisher_fini(&enc_pub, &node);
    rcl_subscription_fini(&cmd_sub, &node);
    rclc_executor_fini(&executor);
    rcl_node_fini(&node);
    rclc_support_fini(&support);
}

void setup() {
    Serial.begin(115200);
    set_microros_serial_transports(Serial);
    state = WAITING_AGENT;
}

void loop() {
    switch (state) {
        case WAITING_AGENT:
            EXECUTE_EVERY_N_MS(500, {
                state = (RMW_RET_OK == rmw_uros_ping_agent(250, 2)) ? AGENT_AVAILABLE : WAITING_AGENT;
            });
            break;

        case AGENT_AVAILABLE:
            state = (createEntities()) ? AGENT_CONNECTED : WAITING_AGENT;
            if (state == WAITING_AGENT) destroyEntities();
            break;

        case AGENT_CONNECTED:
            EXECUTE_EVERY_N_MS(2000, {
                if (RMW_RET_OK != rmw_uros_ping_agent(250, 2)) state = AGENT_DISCONNECTED;
            });

            if (state == AGENT_CONNECTED) {
                EXECUTE_EVERY_N_MS(20, {
                    enc_msg.data = encoder.read();
                    rcl_publish(&enc_pub, &enc_msg, NULL);
                });
                rclc_executor_spin_some(&executor, RCL_MS_TO_NS(10));
            }
            break;

        case AGENT_DISCONNECTED:
            motor.spin(0); 
            destroyEntities();
            state = WAITING_AGENT;
            break;
    }
}