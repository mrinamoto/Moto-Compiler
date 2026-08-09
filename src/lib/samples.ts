export type Sample = {
  id: string;
  en: string;
  bn: string;
  tag: "english" | "bangla" | "mixed" | "input" | "error";
  code: string;
  stdin: string;
};

export const SAMPLES: Sample[] = [
  {
    id: "hello-en",
    en: "1 · Hello world (English)",
    bn: "১ · হ্যালো ওয়ার্ল্ড (ইংরেজি)",
    tag: "english",
    stdin: "",
    code: `// Plain English C — nothing bilingual here.
int main() {
    printf("Hello from Moto Compiler!\\n");

    int a = 12;
    int b = 30;
    printf("%d + %d = %d\\n", a, b, a + b);
    return 0;
}
`,
  },
  {
    id: "hello-bn",
    en: "2 · Hello world (বাংলা only)",
    bn: "২ · হ্যালো ওয়ার্ল্ড (শুধু বাংলা)",
    tag: "bangla",
    stdin: "",
    code: `// সম্পূর্ণ বাংলা কীওয়ার্ড ও বাংলা নাম দিয়ে লেখা।
পূর্ণসংখ্যা main() {
    দেখাও("Moto Compiler থেকে নমস্কার!\\n");

    পূর্ণসংখ্যা প্রথম = ১২;
    পূর্ণসংখ্যা দ্বিতীয় = ৩০;
    দেখাও("%d + %d = %d\\n", প্রথম, দ্বিতীয়, প্রথম + দ্বিতীয়);
    ফেরত ০;
}
`,
  },
  {
    id: "mixed",
    en: "3 · Mixed English + বাংলা",
    bn: "৩ · ইংরেজি ও বাংলা মিশ্রিত",
    tag: "mixed",
    stdin: "",
    code: `// English and বাংলা may be mixed freely in one file.
int main() {
    পূর্ণসংখ্যা ক = 7;
    int b = ৫;

    যদি (ক > b) {
        printf("ক (%d) is greater than b (%d)\\n", ক, b);
    } নাহলে {
        দেখাও("b বড়\\n");
    }

    জন্য (int i = 1; i <= 3; i++) দেখাও("step %d\\n", i);
    ফেরত 0;
}
`,
  },
  {
    id: "input-en",
    en: "4 · Read input, sum & average",
    bn: "৪ · ইনপুট নিয়ে যোগফল ও গড়",
    tag: "input",
    stdin: "4\n10 20 30 40\n",
    code: `// Reads n, then n numbers, and prints the sum and average.
int main() {
    int n;
    printf("How many numbers? ");
    scanf("%d", &n);

    int data[50];
    float total = 0.0;

    for (int i = 0; i < n; i++) {
        scanf("%d", &data[i]);
        total = total + data[i];
    }

    printf("Sum     = %.2f\\n", total);
    printf("Average = %.2f\\n", total / n);
    return 0;
}
`,
  },
  {
    id: "input-bn",
    en: "5 · Grade from marks (বাংলা input)",
    bn: "৫ · নম্বর থেকে গ্রেড (বাংলা ইনপুট)",
    tag: "input",
    stdin: "82\n",
    code: `পূর্ণসংখ্যা main() {
    পূর্ণসংখ্যা নম্বর;
    দেখাও("নম্বর দিন: ");
    নাও("%d", &নম্বর);

    যদি (নম্বর >= ৮০) {
        দেখাও("গ্রেড: A+\\n");
    } নাহলে যদি (নম্বর >= ৭০) {
        দেখাও("গ্রেড: A\\n");
    } নাহলে যদি (নম্বর >= ৬০) {
        দেখাও("গ্রেড: B\\n");
    } নাহলে {
        দেখাও("গ্রেড: F\\n");
    }
    ফেরত ০;
}
`,
  },
  {
    id: "loops",
    en: "6 · Loops, break & continue",
    bn: "৬ · লুপ, থামো ও চলো",
    tag: "mixed",
    stdin: "",
    code: `int main() {
    int i = 0;
    যতক্ষণ (i < 10) {
        i++;
        যদি (i % 2 == 0) চলো;      // continue
        যদি (i > 7) থামো;          // break
        printf("odd: %d\\n", i);
    }

    জন্য (int j = 5; j > 0; j--) {
        দেখাও("countdown %d\\n", j);
    }
    ফেরত 0;
}
`,
  },
  {
    id: "func-en",
    en: "7 · Functions & recursion (English)",
    bn: "৭ · ফাংশন ও রিকার্শন (ইংরেজি)",
    tag: "english",
    stdin: "7\n",
    code: `int factorial(int n) {
    if (n <= 1) return 1;
    return n * factorial(n - 1);
}

int fib(int n) {
    if (n < 2) return n;
    return fib(n - 1) + fib(n - 2);
}

int main() {
    int n;
    printf("n = ");
    scanf("%d", &n);
    printf("factorial(%d) = %d\\n", n, factorial(n));
    printf("fib(%d)       = %d\\n", n, fib(n));
    return 0;
}
`,
  },
  {
    id: "func-bn",
    en: "8 · Functions & recursion (বাংলা)",
    bn: "৮ · ফাংশন ও রিকার্শন (বাংলা)",
    tag: "bangla",
    stdin: "6\n",
    code: `পূর্ণসংখ্যা ফ্যাক্টরিয়াল(পূর্ণসংখ্যা সংখ্যা) {
    যদি (সংখ্যা <= ১) ফেরত ১;
    ফেরত সংখ্যা * ফ্যাক্টরিয়াল(সংখ্যা - ১);
}

পূর্ণসংখ্যা main() {
    পূর্ণসংখ্যা সংখ্যা;
    দেখাও("সংখ্যা = ");
    নাও("%d", &সংখ্যা);
    দেখাও("%d! = %d\\n", সংখ্যা, ফ্যাক্টরিয়াল(সংখ্যা));
    ফেরত ০;
}
`,
  },
  {
    id: "array",
    en: "9 · Array, max & reverse",
    bn: "৯ · অ্যারে, সর্বোচ্চ ও উল্টো",
    tag: "input",
    stdin: "5\n3 17 8 42 11\n",
    code: `int main() {
    int n;
    int a[100];
    scanf("%d", &n);
    for (int i = 0; i < n; i++) scanf("%d", &a[i]);

    int max = a[0];
    for (int i = 1; i < n; i++) {
        if (a[i] > max) max = a[i];
    }
    printf("max = %d\\n", max);

    দেখাও("উল্টো: ");
    জন্য (int i = n - 1; i >= 0; i--) দেখাও("%d ", a[i]);
    দেখাও("\\n");
    return 0;
}
`,
  },
  {
    id: "registers",
    en: "10 · Register pressure demo",
    bn: "১০ · রেজিস্টার চাপের উদাহরণ",
    tag: "english",
    stdin: "",
    code: `// Deeply nested expressions: watch phase 6 recycle registers.
int main() {
    int a = 3, b = 4, c = 5, d = 6;
    int r = ((a + b) * (c - d)) + ((a * c) - (b * d)) + (a + b + c + d);
    printf("r = %d\\n", r);
    return 0;
}
`,
  },
  {
    id: "optimize",
    en: "11 · Optimiser showcase",
    bn: "১১ · অপটিমাইজার প্রদর্শন",
    tag: "english",
    stdin: "",
    code: `// Every line below is simplified by phase 5.
int main() {
    int a = 2 * 3 + 4 * 5;   // constant folding
    int b = a * 1;           // algebraic identity
    int c = b + 0;           // algebraic identity
    int d = c * 0;           // strength reduction to 0
    printf("a=%d b=%d c=%d d=%d\\n", a, b, c, d);
    return 0;
}
`,
  },
  {
    id: "errors",
    en: "12 · Error demo",
    bn: "১২ · ত্রুটির উদাহরণ",
    tag: "error",
    stdin: "",
    code: `int main() {
    int a = 5;
    int a = 6;        // redeclaration
    b = a + 1;        // undeclared identifier
    float f = 2.5;
    int x = f % 2;    // '%' needs integers
    থামো;             // break outside a loop
    unknown(3);       // undefined function
    ফেরত 0;
}
`,
  },
  {
    id: "struct-result",
    en: "13 · Student result (struct + pointer)",
    bn: "১৩ · শিক্ষার্থীর ফলাফল (struct + pointer)",
    tag: "input",
    stdin: "101\nRahim Uddin\n80 75 90\n",
    code: `#include <stdio.h>

struct Student {
    int   id;
    char  name[50];
    float marks[3];
    float total;
    float average;
};

void calculateResult(struct Student *s) {
    s->total   = s->marks[0] + s->marks[1] + s->marks[2];
    s->average = s->total / 3;
}

void displayResult(struct Student s) {
    printf("\\n----- Student Result -----\\n");
    printf("ID      : %d\\n", s.id);
    printf("Name    : %s\\n", s.name);
    printf("Total   : %.2f\\n", s.total);
    printf("Average : %.2f\\n", s.average);
    if (s.average >= 80)      printf("Grade   : A+\\n");
    else if (s.average >= 70) printf("Grade   : A\\n");
    else if (s.average >= 60) printf("Grade   : B\\n");
    else if (s.average >= 50) printf("Grade   : C\\n");
    else if (s.average >= 40) printf("Grade   : D\\n");
    else                      printf("Grade   : F\\n");
}

int main() {
    struct Student student;
    printf("Enter Student ID: ");
    scanf("%d", &student.id);
    printf("Enter Student Name: ");
    scanf(" %[^\\n]", student.name);
    printf("Enter marks of 3 subjects:\\n");
    for (int i = 0; i < 3; i++) {
        printf("Subject %d: ", i + 1);
        scanf("%f", &student.marks[i]);
    }
    calculateResult(&student);
    displayResult(student);
    return 0;
}
`,
  },
  {
    id: "struct-bn",
    en: "14 · Book record (বাংলা struct)",
    bn: "১৪ · বইয়ের তথ্য (বাংলা struct)",
    tag: "mixed",
    stdin: "3 250.5\n",
    code: `কাঠামো Boi {
    পূর্ণসংখ্যা সংখ্যা;
    দশমিক দাম;
};

পূর্ণসংখ্যা main() {
    কাঠামো Boi b;
    লেখো("কয়টি বই ও প্রতি বইয়ের দাম দিন: ");
    নাও("%d %f", &b.সংখ্যা, &b.দাম);
    দশমিক মোট = b.সংখ্যা * b.দাম;
    লেখো("\\nবই     : %d\\n", b.সংখ্যা);
    লেখো("দাম    : %.2f\\n", b.দাম);
    লেখো("মোট    : %.2f\\n", মোট);
    ফেরত 0;
}
`,
  },
];
