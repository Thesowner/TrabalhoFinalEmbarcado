# Sistema Inteligente de Monitoramento e Segurança de Ambientes

Projeto final de Software Embarcado — Universidade Federal de Juiz de Fora.

## Ambiente

- ESP32 clássico; ESP-IDF 6.1.1, com FreeRTOS integrado.
- VS Code com extensão ESP-IDF ou terminal ESP-IDF configurado.
- Dependência `esp-idf-lib/dht` 1.3.0, resolvida pelo manifesto e pelo arquivo `dependencies.lock`.

## Compilação e gravação

Abra esta pasta no VS Code ou no terminal do ESP-IDF. A configuração `sdkconfig` acompanha o projeto. Use o alvo `esp32` e a porta serial correspondente à placa.

```sh
idf.py build
idf.py -p COMx flash monitor
```

Substitua COMx pela porta da placa, por exemplo COM3 no Windows ou
/dev/ttyUSB0 no Linux. O monitor serial usa 115200 bit/s. Na primeira compilação,
o gerenciador de componentes baixa a dependência indicada em dependencies.lock.
O ESP-IDF gera as pastas build e managed_components durante a compilação.

## Ligações

| Sinal | GPIO |
|---|---:|
| DHT11 DATA | 4 |
| LDR (ADC1 CH6) | 34 |
| PIR OUT | 27 |
| Toque capacitivo T9 | 32 |
| RGB vermelho | 13 |
| RGB verde | 14 |
| RGB azul | 25 |
| Buzzer | 26 |

Mantenha os sinais compatíveis com 3,3 V, terra comum para os módulos e alimentação conforme cada dispositivo. O GPIO32 liga-se exclusivamente ao eletrodo (jumper), sem ligação a VCC ou GND. Não toque no eletrodo durante a calibração inicial.

## Operação

O sistema inicia no modo automático. Com movimento e pouca luz, o RGB indica temperatura (azul abaixo de 22 °C, verde de 22 a 28 °C e vermelho acima de 28 °C). O toque alterna o modo de segurança. Quando armado, sem movimento o RGB fica azul; com movimento, pisca em vermelho e aciona o buzzer. A umidade é exibida no monitor serial.

## Organização

`main/` contém as três tarefas, as filas, a lógica de controle e o toque capacitivo. `components/` contém os drivers LDR, PIR, LED RGB e buzzer. O DHT11 é uma dependência externa BSD-3-Clause.
