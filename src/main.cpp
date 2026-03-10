#include <Arduino.h>
#include <micro_ros_platformio.h>
#include <rcl/rcl.h>
#include <rclc/rclc.h>
#include <rclc/executor.h>
#include <std_msgs/msg/int32.h>
#include <std_msgs/msg/bool.h>
#include <rmw_microros/rmw_microros.h>

#include <WiFi.h>
#include <HTTPClient.h>
#include <std_msgs/msg/string.h>

// --- ตั้งค่า Hardware ---
#define BUZZER_PIN 18       
#define MOTOR_PIN 25        
#define ROS_DOMAIN_ID 10    

// micro-ROS Objects
rcl_node_t node;
rclc_support_t support;
rcl_allocator_t allocator;
rclc_executor_t executor;

// Subscribers
rcl_subscription_t rep_sub;
rcl_subscription_t finish_sub;
std_msgs__msg__Int32 rep_msg;
std_msgs__msg__Bool finish_msg;

rcl_subscription_t report_sub;
std_msgs__msg__String report_msg;

// สถานะการเชื่อมต่อ
enum states { WAITING_AGENT, AGENT_AVAILABLE, AGENT_CONNECTED, AGENT_DISCONNECTED } state = WAITING_AGENT;

// WIFI
const char* ssid = "Kittifirst";
const char* password = "12345678";

// Google Script URL
String sheet_url = "https://script.google.com/macros/s/AKfycbwlqDbDQay-FiRmORsE1MZ7xX87ljX5tHNu7lLmYFstV1k06XuZdFNu0NcO1yqNZomYfw/exec";

// --- ฟังก์ชันควบคุมอุปกรณ์ ---

void run_motor() {
    digitalWrite(MOTOR_PIN, HIGH);
    delay(500); 
    digitalWrite(MOTOR_PIN, LOW);
}

void play_rep_sound() {
    ledcWriteTone(0, 2000); 
    delay(100);             
    ledcWriteTone(0, 0);    
}

void play_finish_melody() {
    int melody[] = {523, 659, 784, 1047, 880}; 
    int durations[] = {150, 150, 150, 300, 400};

    for (int i = 0; i < 5; i++) {
        ledcWriteTone(0, melody[i]);
        delay(durations[i]);
        ledcWriteTone(0, 0);
        delay(30); 
    }
}

void play_reset_sound() {
    ledcWriteTone(0, 800); delay(50); ledcWriteTone(0, 0); delay(50);
    ledcWriteTone(0, 600); delay(50); ledcWriteTone(0, 0);
}

// --- Callback Functions ---

void rep_callback(const void * msin) {
    const std_msgs__msg__Int32 * msg = (const std_msgs__msg__Int32 *)msin;

    if (msg->data > 0) {
        play_rep_sound();
        run_motor();
    }
}

void finish_callback(const void * msin) {
    const std_msgs__msg__Bool * msg = (const std_msgs__msg__Bool *)msin;
    
    if (msg->data == true) {
        play_finish_melody();
    } 
    else {
        play_reset_sound();
        state = AGENT_DISCONNECTED; 
    }
}

// --------- GOOGLE SHEET CALLBACK (แก้เฉพาะส่วนนี้) ---------

void report_callback(const void * msin)
{
    const std_msgs__msg__String * msg = (const std_msgs__msg__String *)msin;

    if(msg->data.data == NULL) return;

    String payload = String(msg->data.data);

    int r1 = payload.indexOf(',');
    int r2 = payload.indexOf(',', r1 + 1);

    if(r1 < 0 || r2 < 0) return;

    String reps = payload.substring(0, r1);
    String speed = payload.substring(r1 + 1, r2);
    String cal = payload.substring(r2 + 1);

    String url = sheet_url +
        "?reps=" + reps +
        "&speed=" + speed +
        "&cal=" + cal;

    if (WiFi.status() == WL_CONNECTED)
    {
        HTTPClient http;

        http.begin(url);

        int httpCode = http.GET();

        Serial.print("HTTP CODE: ");
        Serial.println(httpCode);

        http.end();
    }
}

// --- การจัดการ Entities ---

bool create_entities() {

    allocator = rcl_get_default_allocator();

    rcl_init_options_t init_options = rcl_get_zero_initialized_init_options();
    rcl_init_options_init(&init_options, allocator);
    rcl_init_options_set_domain_id(&init_options, ROS_DOMAIN_ID);

    if (rclc_support_init_with_options(&support, 0, NULL, &init_options, &allocator) != RCL_RET_OK) return false;

    if (rclc_node_init_default(&node, "gym_buzzer_motor_node", "", &support) != RCL_RET_OK) return false;

    rclc_subscription_init_default(
        &rep_sub,
        &node,
        ROSIDL_GET_MSG_TYPE_SUPPORT(std_msgs, msg, Int32),
        "/workout/reps"
    );

    rclc_subscription_init_default(
        &finish_sub,
        &node,
        ROSIDL_GET_MSG_TYPE_SUPPORT(std_msgs, msg, Bool),
        "/workout/finish"
    );

    rclc_subscription_init_default(
        &report_sub,
        &node,
        ROSIDL_GET_MSG_TYPE_SUPPORT(std_msgs, msg, String),
        "/workout/report_data"
    );

    // สำคัญสำหรับ micro-ROS string
    report_msg.data.data = (char*) malloc(100);
    report_msg.data.size = 0;
    report_msg.data.capacity = 100;

    rclc_executor_init(&executor, &support.context, 3, &allocator);

    rclc_executor_add_subscription(
        &executor,
        &rep_sub,
        &rep_msg,
        &rep_callback,
        ON_NEW_DATA
    );

    rclc_executor_add_subscription(
        &executor,
        &finish_sub,
        &finish_msg,
        &finish_callback,
        ON_NEW_DATA
    );

    rclc_executor_add_subscription(
        &executor,
        &report_sub,
        &report_msg,
        &report_callback,
        ON_NEW_DATA
    );

    return true;
}

void destroy_entities() {

    rmw_context_t * rmw_context = rcl_context_get_rmw_context(&support.context);
    (void) rmw_uros_set_context_entity_destroy_session_timeout(rmw_context, 0);

    rcl_subscription_fini(&rep_sub, &node);
    rcl_subscription_fini(&finish_sub, &node);
    rcl_subscription_fini(&report_sub, &node);

    rclc_executor_fini(&executor);
    rcl_node_fini(&node);
    rclc_support_fini(&support);
}

void setup() {

    Serial.begin(115200);

    set_microros_serial_transports(Serial);

    WiFi.begin(ssid, password);

    while (WiFi.status() != WL_CONNECTED) {
        delay(500);
    }

    ledcSetup(0, 2000, 8);
    ledcAttachPin(BUZZER_PIN, 0);

    pinMode(MOTOR_PIN, OUTPUT);
    digitalWrite(MOTOR_PIN, LOW);

    state = WAITING_AGENT;
}

void loop() {

    switch (state) {

        case WAITING_AGENT:

            if (RMW_RET_OK == rmw_uros_ping_agent(100, 1)) {
                state = AGENT_AVAILABLE;
            }

        break;

        case AGENT_AVAILABLE:

            state = (create_entities()) ? AGENT_CONNECTED : WAITING_AGENT;

        break;

        case AGENT_CONNECTED:

            if (RMW_RET_OK != rmw_uros_ping_agent(100, 1)) {

                state = AGENT_DISCONNECTED;

            } else {

                rclc_executor_spin_some(&executor, RCL_MS_TO_NS(10));

            }

        break;

        case AGENT_DISCONNECTED:

            destroy_entities();
            state = WAITING_AGENT;

        break;

    }

}