#define SENSOR_PIN A0
#define NOISE_PIN A1
#define ACTUATOR_PIN 9
#define NUM_SAMPLES 10
#define TEMP_THRESHOLD 30

float samples[NUM_SAMPLES];
int index = 0;

// 1st-Order IIR Filter parameters
float alpha = 0.1;
float iirTemp = 0;

void setup() {
  Serial.begin(9600);
  pinMode(ACTUATOR_PIN, OUTPUT);
  iirTemp = analogRead(SENSOR_PIN) * (5.0 / 1023.0) * 100.0;  // Start at current room temp
}

void loop() {
  float raw = analogRead(SENSOR_PIN);
  float voltage = raw * (5.0 / 1023.0);   // Convert to volts
  float temperature = voltage * 100.0;    // Celsius (for LM35)

  // Read potentiometer to add simulated noise (-5.12 C to +5.11 C)
  int pot = analogRead(NOISE_PIN);
  float noise = (pot - 512) * 0.01;
  float noisyTemp = temperature + noise;

  samples[index] = noisyTemp;
  index = (index + 1) % NUM_SAMPLES;

   // Measure filter calculation time in microseconds
  unsigned long startUs = micros();

  // Calculate Moving Average
  float sum = 0;
  for (int i = 0; i < NUM_SAMPLES; i++) {
    sum += samples[i];
  }
  float filteredTemp = sum / NUM_SAMPLES;

  unsigned long filterLatencyUs = micros() - startUs;

  // Calculate 1st-Order IIR Filter
  iirTemp = alpha * noisyTemp + (1.0 - alpha) * iirTemp;

  // Serial Plotter format: Label:Value,Label:Value,Label:Value
  Serial.print("Raw_Temp:");
  Serial.print(noisyTemp);
  Serial.print(",Filtered_Temp:");
  Serial.print(filteredTemp);
  Serial.print(",IIR_Temp:");
  Serial.println(iirTemp);
  Serial.print(",Latency_us:");
  Serial.println(filterLatencyUs);

  // Control actuator
  if (filteredTemp > TEMP_THRESHOLD) {
    tone(ACTUATOR_PIN, 1000);
  } else {
    noTone(ACTUATOR_PIN);
  }

  delay(200);
}
