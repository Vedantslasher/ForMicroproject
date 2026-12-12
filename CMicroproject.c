#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <time.h>
#include <math.h>

#define CATEGORIES 6
#define MAX_MONTHS 60
#define MAX_NAME 80
#define SAVE_FILE "expense_tracker.txt"
#define RECOMMENDATIONS_FILE "recommendations.txt"
#define REPORT_FILE "expense_report.txt"
#define MAX_MONEY 1000000000.0

static const char *CATEGORY_NAMES[CATEGORIES] = {
    "Food", "Transport", "Shopping", "Education", "Entertainment", "Miscellaneous"
};

static const char *BADGE_NAMES[3] = {
    "First Expense",
    "Budget Ninja",
    "Financial Legend"
};

static const char *FUN_BADGE_NAMES[3] = {
    "Expense Logger",
    "Steady Saver",
    "Planning Pro"
};

typedef struct {
    char label[MAX_NAME];
    double income;
    double emi;
    double budget;
    double total;
    double savingsPercent;
    int withinBudget;
} CompletedMonth;

typedef struct {
    char name[MAX_NAME];
    double target;
    char targetDate[MAX_NAME];
} SavingsGoal;

typedef struct {
    double income;
    double emi;
    double budget;
    double expenses[CATEGORIES];
    double allocations[CATEGORIES];
    int allocationActive;
    double plannedSavings;
    double savingsGoalPercent;
    int firstExpense;
    int earnedBadges[3];
    int funBadges[3];
    CompletedMonth completed[MAX_MONTHS];
    int completedCount;
    SavingsGoal savingsGoal;
    int reminderEnabled;
    int reminderDay;
    char lastUpdateDate[MAX_NAME];
    int setupComplete;
} Tracker;

/* ===== Basic input helpers ===== */

static void trim(char *text)
{
    char *start = text;

    while (*start != '\0' && isspace((unsigned char)*start)) {
        start++;
    }

    if (start != text) {
        memmove(text, start, strlen(start) + 1);
    }

    size_t length = strlen(text);
    while (length > 0 && isspace((unsigned char)text[length - 1])) {
        text[--length] = '\0';
    }
}

static int readLine(const char *prompt, char *text, size_t size)
{
    printf("%s", prompt);

    if (fgets(text, (int)size, stdin) == NULL) {
        text[0] = '\0';
        if (feof(stdin)) {
            printf("End of input received. Exiting cleanly.\n");
            return -1;
        }
        clearerr(stdin);
        printf("Input could not be read. Please try again.\n");
        return 0;
    }

    text[strcspn(text, "\n\r")] = '\0';
    trim(text);

    if (text[0] == '\0') {
        printf("Input cannot be empty. Please try again.\n");
        return 0;
    }

    return 1;
}

static int readOptionalLine(const char *prompt, char *text, size_t size)
{
    printf("%s", prompt);
    if (fgets(text, (int)size, stdin) == NULL) {
        text[0] = '\0';
        if (feof(stdin)) {
            printf("End of input received. Exiting cleanly.\n");
            return -1;
        }
        clearerr(stdin);
        printf("Input could not be read. Please try again.\n");
        return 0;
    }
    text[strcspn(text, "\n\r")] = '\0';
    trim(text);
    return 1;
}

static int readIntRange(const char *prompt, int minimum, int maximum,
                        int allowCancel, int *value)
{
    char text[100];

    for (;;) {
        int status = readLine(prompt, text, sizeof(text));
        if (status < 0) return -1;
        if (status == 0) continue;

        char *end;
        errno = 0;
        long number = strtol(text, &end, 10);

        if (errno != 0 || end == text || *end != '\0') {
            printf("Please enter a whole number only.\n");
            continue;
        }

        if (allowCancel && number == 0) {
            *value = 0;
            printf("Cancelled.\n");
            return 0;
        }

        if (number < minimum || number > maximum) {
            printf("Please enter a value from %d to %d.\n", minimum, maximum);
            continue;
        }

        *value = (int)number;
        return 1;
    }
}

static int readDoubleRange(const char *prompt, double minimum, double maximum,
                           int allowCancel, double *value)
{
    char text[100];

    for (;;) {
        int status = readLine(prompt, text, sizeof(text));
        if (status < 0) return -1;
        if (status == 0) continue;

        char *end;
        errno = 0;
        double number = strtod(text, &end);

        if (errno != 0 || end == text || *end != '\0' || !isfinite(number)) {
            printf("Please enter a valid number, for example 250.50.\n");
            continue;
        }

        if (allowCancel && number == 0.0) {
            *value = 0.0;
            printf("Cancelled.\n");
            return 0;
        }

        if (number < minimum || number > maximum) {
            printf("Please enter a value from %.2f to %.2f.\n", minimum, maximum);
            continue;
        }

        *value = number;
        return 1;
    }
}

/* ===== File handling ===== */

static int validMonthLabel(const char *label);
static int parseSavedDouble(const char *text, double minimum, double maximum, double *value);

static int loadTracker(Tracker *tracker)
{
    memset(tracker, 0, sizeof(*tracker));
    tracker->savingsGoalPercent = 20.0;

    FILE *file = fopen(SAVE_FILE, "r");
    if (file == NULL) {
        if (errno == ENOENT) {
            printf("No save file found. Starting with sensible defaults.\n");
        } else {
            printf("Could not open '%s' for reading: %s\n", SAVE_FILE, strerror(errno));
        }
        return 0;
    }

    char line[300];
    int dataLines = 0;

    while (fgets(line, sizeof(line), file) != NULL) {
        line[strcspn(line, "\n\r")] = '\0';

        if (strncmp(line, "VERSION=", 8) == 0) {
            dataLines++;
        } else if (strncmp(line, "INCOME=", 7) == 0) {
            double value;
            if (parseSavedDouble(line + 7, 0.0, MAX_MONEY, &value)) tracker->income = value;
            else printf("Warning: invalid saved INCOME value was ignored.\n");
        } else if (strncmp(line, "EMI=", 4) == 0) {
            double value;
            if (parseSavedDouble(line + 4, 0.0, MAX_MONEY, &value)) tracker->emi = value;
            else printf("Warning: invalid saved EMI value was ignored.\n");
        } else if (strncmp(line, "BUDGET=", 7) == 0) {
            double value;
            if (parseSavedDouble(line + 7, 0.0, MAX_MONEY, &value)) tracker->budget = value;
            else printf("Warning: invalid saved BUDGET value was ignored.\n");
        } else if (strncmp(line, "GOAL_PERCENT=", 13) == 0) {
            double value;
            if (parseSavedDouble(line + 13, 0.0, 100.0, &value)) tracker->savingsGoalPercent = value;
            else printf("Warning: invalid saved GOAL_PERCENT value was ignored.\n");
        } else if (strncmp(line, "PLANNED_SAVINGS=", 16) == 0) {
            double value;
            if (parseSavedDouble(line + 16, 0.0, MAX_MONEY, &value)) tracker->plannedSavings = value;
            else printf("Warning: invalid saved PLANNED_SAVINGS value was ignored.\n");
        } else if (strncmp(line, "ALLOCATION_ACTIVE=", 18) == 0) {
            sscanf(line + 18, "%d", &tracker->allocationActive);
        } else if (strncmp(line, "ALLOCATION=", 11) == 0) {
            int category;
            double amount;
            if (sscanf(line + 11, "%d,%lf", &category, &amount) == 2 &&
                category >= 0 && category < CATEGORIES) {
                tracker->allocations[category] = amount;
            }
        } else if (strncmp(line, "FIRST_EXPENSE=", 14) == 0) {
            sscanf(line + 14, "%d", &tracker->firstExpense);
        } else if (strncmp(line, "EXPENSE=", 8) == 0) {
            int category;
            double amount;
            if (sscanf(line + 8, "%d,%lf", &category, &amount) == 2 &&
                category >= 0 && category < CATEGORIES) {
                tracker->expenses[category] = amount;
            }
        } else if (strncmp(line, "BADGE=", 6) == 0) {
            int badge;
            if (sscanf(line + 6, "%d", &badge) == 1 && badge >= 0 && badge < 3) {
                tracker->earnedBadges[badge] = 1;
            }
        } else if (strncmp(line, "FUN_BADGE=", 10) == 0) {
            int badge;
            if (sscanf(line + 10, "%d", &badge) == 1 && badge >= 0 && badge < 3) {
                tracker->funBadges[badge] = 1;
            }
        } else if (strncmp(line, "GOAL_NAME=", 10) == 0) {
            strncpy(tracker->savingsGoal.name, line + 10, MAX_NAME - 1);
            tracker->savingsGoal.name[MAX_NAME - 1] = '\0';
        } else if (strncmp(line, "GOAL_TARGET=", 12) == 0) {
            sscanf(line + 12, "%lf", &tracker->savingsGoal.target);
        } else if (strncmp(line, "GOAL_DATE=", 10) == 0) {
            strncpy(tracker->savingsGoal.targetDate, line + 10, MAX_NAME - 1);
            tracker->savingsGoal.targetDate[MAX_NAME - 1] = '\0';
        } else if (strncmp(line, "REMINDER_ENABLED=", 17) == 0) {
            sscanf(line + 17, "%d", &tracker->reminderEnabled);
        } else if (strncmp(line, "REMINDER_DAY=", 13) == 0) {
            sscanf(line + 13, "%d", &tracker->reminderDay);
        } else if (strncmp(line, "LAST_UPDATE=", 12) == 0) {
            strncpy(tracker->lastUpdateDate, line + 12, MAX_NAME - 1);
            tracker->lastUpdateDate[MAX_NAME - 1] = '\0';
        } else if (strncmp(line, "MONTH=", 6) == 0) {
            if (tracker->completedCount < MAX_MONTHS) {
                CompletedMonth *month = &tracker->completed[tracker->completedCount];
                char label[MAX_NAME];
                if (sscanf(line + 6, "%79[^,],%lf,%lf,%lf,%lf,%lf,%d",
                           label, &month->income, &month->emi, &month->budget,
                           &month->total, &month->savingsPercent,
                           &month->withinBudget) == 7) {
                    strncpy(month->label, label, sizeof(month->label) - 1);
                    month->label[sizeof(month->label) - 1] = '\0';
                    tracker->completedCount++;
                } else if (sscanf(line + 6, "%79[^,],%lf,%lf,%lf,%lf,%d",
                                  label, &month->income, &month->budget,
                                  &month->total, &month->savingsPercent,
                                  &month->withinBudget) == 6) {
                    month->emi = 0.0;
                    strncpy(month->label, label, sizeof(month->label) - 1);
                    month->label[sizeof(month->label) - 1] = '\0';
                    tracker->completedCount++;
                }
            }
        }
    }

    if (ferror(file)) {
        printf("An error occurred while reading '%s'. Some data may be missing.\n", SAVE_FILE);
    }

    if (fclose(file) != 0) {
        printf("Could not close '%s' after reading.\n", SAVE_FILE);
    } else if (dataLines > 0) {
        printf("Saved tracker data loaded successfully.\n");
    }

    if (tracker->income > 0.0 && tracker->emi <= tracker->income &&
        tracker->budget >= 0.0) {
        tracker->setupComplete = 1;
    }

    return 1;
}

static int saveTracker(const Tracker *tracker)
{
    FILE *file = fopen(SAVE_FILE, "w");
    if (file == NULL) {
        printf("ERROR: Could not open '%s' for writing: %s\n", SAVE_FILE, strerror(errno));
        return 0;
    }

    fprintf(file, "VERSION=2\n");
    fprintf(file, "INCOME=%.2f\n", tracker->income);
    fprintf(file, "EMI=%.2f\n", tracker->emi);
    fprintf(file, "BUDGET=%.2f\n", tracker->budget);
    fprintf(file, "GOAL_PERCENT=%.2f\n", tracker->savingsGoalPercent);
    fprintf(file, "PLANNED_SAVINGS=%.2f\n", tracker->plannedSavings);
    fprintf(file, "ALLOCATION_ACTIVE=%d\n", tracker->allocationActive);
    fprintf(file, "FIRST_EXPENSE=%d\n", tracker->firstExpense);

    for (int i = 0; i < CATEGORIES; i++) {
        fprintf(file, "EXPENSE=%d,%.2f\n", i, tracker->expenses[i]);
        fprintf(file, "ALLOCATION=%d,%.2f\n", i, tracker->allocations[i]);
    }

    for (int i = 0; i < 3; i++) {
        if (tracker->earnedBadges[i]) fprintf(file, "BADGE=%d\n", i);
        if (tracker->funBadges[i]) fprintf(file, "FUN_BADGE=%d\n", i);
    }

    fprintf(file, "GOAL_NAME=%s\n", tracker->savingsGoal.name);
    fprintf(file, "GOAL_TARGET=%.2f\n", tracker->savingsGoal.target);
    fprintf(file, "GOAL_DATE=%s\n", tracker->savingsGoal.targetDate);
    fprintf(file, "REMINDER_ENABLED=%d\n", tracker->reminderEnabled);
    fprintf(file, "REMINDER_DAY=%d\n", tracker->reminderDay);
    fprintf(file, "LAST_UPDATE=%s\n", tracker->lastUpdateDate);

    for (int i = 0; i < tracker->completedCount; i++) {
        const CompletedMonth *month = &tracker->completed[i];
        fprintf(file, "MONTH=%s,%.2f,%.2f,%.2f,%.2f,%.2f,%d\n",
                month->label, month->income, month->emi, month->budget,
                month->total, month->savingsPercent, month->withinBudget);
    }

    if (ferror(file)) {
        printf("ERROR: An error occurred while writing '%s'.\n", SAVE_FILE);
        fclose(file);
        return 0;
    }

    if (fclose(file) != 0) {
        printf("ERROR: Could not close '%s' after saving.\n", SAVE_FILE);
        return 0;
    }

    printf("Saved successfully to '%s'.\n", SAVE_FILE);
    return 1;
}

/* ===== Arithmetic and display ===== */

static double totalExpenses(const Tracker *tracker)
{
    double total = 0.0;
    for (int i = 0; i < CATEGORIES; i++) {
        total += tracker->expenses[i];
    }
    return total;
}

static double savingsAmount(const Tracker *tracker)
{
    if (tracker->income <= 0.0) return 0.0;
    double afterEmi = tracker->income - tracker->emi;
    if (afterEmi <= 0.0) return 0.0;
    double amount = afterEmi - totalExpenses(tracker);
    return amount > 0.0 ? amount : 0.0;
}

static double savingsPercent(const Tracker *tracker)
{
    if (tracker->income <= 0.0) return 0.0;
    double afterEmi = tracker->income - tracker->emi;
    if (afterEmi <= 0.0) return 0.0;
    return (savingsAmount(tracker) / afterEmi) * 100.0;
}

static int highestCategory(const Tracker *tracker)
{
    int highest = 0;
    for (int i = 1; i < CATEGORIES; i++) {
        if (tracker->expenses[i] > tracker->expenses[highest]) {
            highest = i;
        }
    }
    return highest;
}

static void showBudgetProgress(const Tracker *tracker)
{
    double total = totalExpenses(tracker);

    printf("\nBudget progress: ");
    if (tracker->budget <= 0.0) {
        printf("No monthly budget set.\n");
        return;
    }

    double percent = (total / tracker->budget) * 100.0;
    if (percent < 80.0) {
        printf("%.1f%% used (%.2f remaining). On track.\n",
               percent, tracker->budget - total);
    } else if (percent <= 100.0) {
        printf("%.1f%% used (%.2f remaining). Approaching the budget limit.\n",
               percent, tracker->budget - total);
    } else {
        printf("%.1f%% used (%.2f over budget). Warning: budget exceeded!\n",
               percent, total - tracker->budget);
    }
}

static void setupTracker(Tracker *tracker)
{
    double income, emi, budget, plannedSavings;
    int mode;

    printf("\n========== TRACKER SETUP =========\n");
    if (!readDoubleRange("Enter monthly income (Rs): ", 0.0, MAX_MONEY, 0, &income)) return;
    if (!readDoubleRange("Enter monthly recurring EMI (Rs): ", 0.0, MAX_MONEY, 0, &emi)) return;

    if (emi > income) {
        printf("Warning: EMI is higher than income. No allocation can be created safely.\n");
        return;
    }

    double afterEmi = income - emi;
    printf("Calculation: income Rs. %.2f - EMI Rs. %.2f = Rs. %.2f after EMI.\n",
           income, emi, afterEmi);

    if (!readIntRange("Choose savings method (1 = percentage, 2 = fixed amount): ", 1, 2, 0, &mode)) return;
    if (mode == 1) {
        double percent;
        if (!readDoubleRange("Choose savings percentage of amount after EMI (0-100): ",
                             0.0, 100.0, 0, &percent)) return;
        plannedSavings = afterEmi * percent / 100.0;
        tracker->savingsGoalPercent = percent;
    } else {
        if (!readDoubleRange("Enter fixed planned savings amount (Rs): ",
                             0.0, afterEmi, 0, &plannedSavings)) return;
        tracker->savingsGoalPercent = afterEmi > 0.0 ? plannedSavings * 100.0 / afterEmi : 0.0;
    }

    if (emi + plannedSavings > income) {
        printf("Warning: EMI plus planned savings exceeds income. Nothing was saved.\n");
        return;
    }

    double available = afterEmi - plannedSavings;
    printf("Amount available for other spending: Rs. %.2f\n", available);

    if (!readDoubleRange("Enter monthly category budget (Rs): ",
                         0.0, available, 0, &budget)) return;

    tracker->income = income;
    tracker->emi = emi;
    tracker->budget = budget;
    tracker->plannedSavings = plannedSavings;

    char answer[20];
    if (readLine("Create or revise an optional budget allocation? (y/n): ", answer, sizeof(answer)) &&
        strlen(answer) == 1 && tolower((unsigned char)answer[0]) == 'y') {
        double allocations[CATEGORIES];
        memset(allocations, 0, sizeof(allocations));
        double totalAlloc = 0.0;

        printf("\nAvailable after EMI and planned savings: Rs. %.2f\n", available);
        for (int i = 0; i < CATEGORIES; i++) {
            char prompt[100];
            snprintf(prompt, sizeof(prompt), "Enter allocation for %s (Rs): ", CATEGORY_NAMES[i]);
            if (!readDoubleRange(prompt, 0.0, available, 0, &allocations[i])) return;
            totalAlloc += allocations[i];
        }

        if (totalAlloc > available) {
            printf("Requested allocations total Rs. %.2f, exceeding Rs. %.2f available.\n", totalAlloc, available);
            printf("No allocation was saved. Please enter smaller targets next time.\n");
            tracker->allocationActive = 0;
        } else {
            printf("\nReview proposed allocation:\n");
            for (int i = 0; i < CATEGORIES; i++) {
                printf("%-15s Rs. %.2f\n", CATEGORY_NAMES[i], allocations[i]);
            }
            printf("Total allocation: Rs. %.2f (available: Rs. %.2f)\n", totalAlloc, available);

            if (readLine("Save this proposed allocation? (y/n): ", answer, sizeof(answer)) &&
                strlen(answer) == 1 && tolower((unsigned char)answer[0]) == 'y') {
                memcpy(tracker->allocations, allocations, sizeof(allocations));
                tracker->allocationActive = 1;
                tracker->budget = totalAlloc;
                printf("Allocation plan saved as a suggestion. It can be edited next time.\n");
            } else {
                printf("Allocation not saved. The tracker setup was kept.\n");
            }
        }
    }

    printf("\nSetup complete. Income, EMI, budget, and planned savings saved.\n");
    saveTracker(tracker);
}

static void addExpense(Tracker *tracker)
{
    printf("\n========== ADD EXPENSE =========\n");
    for (int i = 0; i < CATEGORIES; i++) {
        printf("%d. %s\n", i + 1, CATEGORY_NAMES[i]);
    }

    int category;
    if (!readIntRange("Select category (0 cancels): ", 1, CATEGORIES, 1, &category)) {
        return;
    }

    double amount;
    if (!readDoubleRange("Enter expense amount (Rs; 0 cancels): ",
                         0.0, MAX_MONEY, 1, &amount)) {
        return;
    }

    if (amount == 0.0) {
        printf("Expense not added.\n");
        return;
    }

    tracker->expenses[category - 1] += amount;
    if (tracker->expenses[category - 1] > MAX_MONEY) {
        tracker->expenses[category - 1] -= amount;
        printf("That entry would make a category total too large. Expense not added.\n");
        return;
    }

    if (!tracker->firstExpense) {
        tracker->firstExpense = 1;
        printf("First expense recorded!\n");
    }

    time_t now = time(NULL);
    struct tm *local = localtime(&now);
    if (local != NULL) {
        snprintf(tracker->lastUpdateDate, sizeof(tracker->lastUpdateDate),
                 "%04d-%02d-%02d", local->tm_year + 1900,
                 local->tm_mon + 1, local->tm_mday);
    }

    printf("Added Rs. %.2f to %s.\n", amount,
           CATEGORY_NAMES[category - 1]);

    saveTracker(tracker);
    showBudgetProgress(tracker);
}

static void viewSummary(const Tracker *tracker)
{
    double total = totalExpenses(tracker);
    double saved = savingsAmount(tracker);

    printf("\n========== EXPENSE SUMMARY =========\n");
    for (int i = 0; i < CATEGORIES; i++) {
        printf("%-15s Rs. %10.2f\n", CATEGORY_NAMES[i], tracker->expenses[i]);
    }

    printf("------------------------------------------\n");
    printf("Monthly Income       Rs. %.2f\n", tracker->income);
    printf("Monthly Budget       Rs. %.2f\n", tracker->budget);
    printf("Total Expenses       Rs. %.2f\n", total);
    printf("Remaining Budget     Rs. %.2f\n", tracker->budget - total);
    printf("Amount Saved         Rs. %.2f\n", saved);
    printf("Savings Percentage   %.2f%%\n", savingsPercent(tracker));
    printf("Savings Goal         %.2f%%\n", tracker->savingsGoalPercent);

    if (total > 0.0) {
        int highest = highestCategory(tracker);
        printf("Highest category     %s (Rs. %.2f)\n",
               CATEGORY_NAMES[highest], tracker->expenses[highest]);
        for (int i = 0; i < CATEGORIES; i++) {
            printf("%s share            %.1f%%\n",
                   CATEGORY_NAMES[i], (tracker->expenses[i] / total) * 100.0);
        }
        if (tracker->income > 0.0) {
            printf("Income spent         %.2f%%\n", (total / tracker->income) * 100.0);
        }
    }

    printf("Estimated totals only; this summary is based on entered data.\n");

    showBudgetProgress(tracker);
}

static int writeRecommendations(const char *lines[], int count);

static void showAnalysisAndRecommendations(Tracker *tracker)
{
    const char *lines[10];
    char savingsText[160];
    char goalText[160];
    int count = 0;

    double total = totalExpenses(tracker);

    printf("\n========== SPENDING ANALYSIS AND RECOMMENDATIONS =========\n");
    viewSummary(tracker);

    if (total == 0.0) {
        lines[count++] = "No expenses are recorded yet. Add expenses to receive useful observations.";
    } else {
        if (tracker->expenses[0] > total * 0.35) {
            lines[count++] = "Food spending is your largest pattern (over 35% of spending); you may be a Foodie.";
        }

        if (tracker->expenses[2] > total * 0.30) {
            lines[count++] = "Shopping is a large share of expenses (over 30%); you may enjoy shopping.";
        }

        if (tracker->budget > 0.0 && total > tracker->budget) {
            lines[count++] = "Spending is over budget. Review optional planned purchases and avoid new non-essential expenses.";
        } else if (tracker->budget > 0.0 && total >= tracker->budget * 0.80) {
            lines[count++] = "Spending is close to the budget. Plan remaining needs before optional purchases.";
        } else {
            lines[count++] = "Spending is within the budget limit. Keep records current for accurate estimates.";
        }

        if (tracker->income > 0.0) {
            double savedPercent = savingsPercent(tracker);
            snprintf(savingsText, sizeof(savingsText),
                     "Estimated savings are Rs. %.2f (%.2f%% of income).",
                     tracker->income - total, savedPercent);
            lines[count++] = savingsText;

            if (savedPercent < tracker->savingsGoalPercent) {
                snprintf(goalText, sizeof(goalText),
                         "Your chosen savings goal is %.2f%%. Review optional spending while protecting essential needs.",
                         tracker->savingsGoalPercent);
                lines[count++] = goalText;
            } else {
                lines[count++] = "You are meeting your chosen savings goal. Keep progress realistic and sustainable.";
            }
        } else {
            lines[count++] = "Income is zero, so savings percentage is unavailable. Set income before comparing savings.";
        }

        lines[count++] = "A short purchase waiting period can help before optional spending decisions.";
    }

    lines[count++] = "Recommendations are general educational guidance, not financial-product advice.";
    writeRecommendations(lines, count);
}

static int writeRecommendations(const char *lines[], int count)
{
    FILE *file = fopen(RECOMMENDATIONS_FILE, "w");
    if (file == NULL) {
        printf("ERROR: Could not open '%s' for writing: %s\n",
               RECOMMENDATIONS_FILE, strerror(errno));
        return 0;
    }

    printf("\n========== RECOMMENDATIONS =========\n");
    for (int i = 0; i < count; i++) {
        fprintf(file, "%s\n", lines[i]);
        printf("- %s\n", lines[i]);
    }

    if (ferror(file)) {
        printf("ERROR: Writing '%s' failed.\n", RECOMMENDATIONS_FILE);
        fclose(file);
        return 0;
    }

    if (fclose(file) != 0) {
        printf("ERROR: Could not close '%s' after saving.\n",
               RECOMMENDATIONS_FILE);
        return 0;
    }

    printf("Latest recommendations saved in '%s'.\n", RECOMMENDATIONS_FILE);
    return 1;
}

/* ===== Completed months and achievements ===== */

static int validMonthLabel(const char *label)
{
    if (strlen(label) != 7 || label[4] != '-' ||
        !isdigit((unsigned char)label[0]) || !isdigit((unsigned char)label[1]) ||
        !isdigit((unsigned char)label[2]) || !isdigit((unsigned char)label[3]) ||
        !isdigit((unsigned char)label[5]) || !isdigit((unsigned char)label[6])) {
        return 0;
    }

    int month = (label[5] - '0') * 10 + (label[6] - '0');
    return month >= 1 && month <= 12;
}

static int monthAlreadyExists(const Tracker *tracker, const char *label)
{
    for (int i = 0; i < tracker->completedCount; i++) {
        if (strcmp(tracker->completed[i].label, label) == 0) {
            return 1;
        }
    }
    return 0;
}

static int consecutiveWithinBudget(const Tracker *tracker)
{
    int streak = 0;
    for (int i = tracker->completedCount - 1; i >= 0; i--) {
        if (!tracker->completed[i].withinBudget) {
            break;
        }
        streak++;
    }
    return streak;
}

static void earnBadge(Tracker *tracker, int badge)
{
    if (badge < 0 || badge >= 3 || tracker->earnedBadges[badge]) {
        return;
    }

    tracker->earnedBadges[badge] = 1;
    printf("BADGE EARNED: %s\n", BADGE_NAMES[badge]);
}

static void updateAchievements(Tracker *tracker)
{
    int oldRetained[3];
    int oldFun[3];
    memcpy(oldRetained, tracker->earnedBadges, sizeof(oldRetained));
    memcpy(oldFun, tracker->funBadges, sizeof(oldFun));

    if (tracker->firstExpense) earnBadge(tracker, 0);

    int budgetStreak = consecutiveWithinBudget(tracker);
    if (budgetStreak >= 6) earnBadge(tracker, 1);

    int legendStreak = 0;
    for (int i = tracker->completedCount - 1; i >= 0 && legendStreak < 6; i--) {
        if (!tracker->completed[i].withinBudget ||
            tracker->completed[i].income <= 0.0 || tracker->completed[i].budget <= 0.0 ||
            tracker->completed[i].total <= 0.0 || tracker->completed[i].total > tracker->completed[i].budget ||
            tracker->completed[i].savingsPercent < tracker->savingsGoalPercent) break;
        legendStreak++;
    }
    if (legendStreak >= 6) earnBadge(tracker, 2);

    if (totalExpenses(tracker) > 0.0 && !tracker->funBadges[0]) {
        tracker->funBadges[0] = 1;
        printf("FUN BADGE EARNED: %s\n", FUN_BADGE_NAMES[0]);
    }
    if (tracker->completedCount >= 3 && !tracker->funBadges[1]) {
        int confirmedPositive = 0;
        for (int i = tracker->completedCount - 1, count = 0; i >= 0 && count < 3; i--, count++) {
            if (tracker->completed[i].savingsPercent >= tracker->savingsGoalPercent)
                confirmedPositive++;
        }
        if (confirmedPositive >= 3) {
            tracker->funBadges[1] = 1;
            printf("FUN BADGE EARNED: %s\n", FUN_BADGE_NAMES[1]);
        }
    }
    if (tracker->allocationActive && tracker->allocations[0] >= 0.0 && !tracker->funBadges[2]) {
        tracker->funBadges[2] = 1;
        printf("FUN BADGE EARNED: %s\n", FUN_BADGE_NAMES[2]);
    }

    int changed = 0;
    for (int i = 0; i < 3; i++) {
        if (oldRetained[i] != tracker->earnedBadges[i] || oldFun[i] != tracker->funBadges[i]) changed = 1;
    }
    if (changed) saveTracker(tracker);
}

static void completeMonth(Tracker *tracker)
{
    char label[MAX_NAME];

    printf("\n========== COMPLETE MONTH =========\n");
    if (!readLine("Enter month label (YYYY-MM, for example 2026-12; 0 cancels): ",
                  label, sizeof(label))) {
        return;
    }

    if (strcmp(label, "0") == 0) {
        printf("Cancelled.\n");
        return;
    }

    if (!validMonthLabel(label)) {
        printf("Invalid month label. Use YYYY-MM with a month from 01 to 12.\n");
        return;
    }

    if (monthAlreadyExists(tracker, label)) {
        printf("That month is already marked complete.\n");
        return;
    }

    double total = totalExpenses(tracker);
    viewSummary(tracker);

    char answer[20];
    if (!readLine("Confirm this month is complete and record its totals? (y/n): ",
                  answer, sizeof(answer))) {
        return;
    }

    if (tolower((unsigned char)answer[0]) != 'y' || strlen(answer) != 1) {
        printf("Month completion cancelled. Totals were not changed.\n");
        return;
    }

    if (tracker->completedCount >= MAX_MONTHS) {
        memmove(&tracker->completed[0], &tracker->completed[1],
                (MAX_MONTHS - 1) * sizeof(CompletedMonth));
        tracker->completedCount = MAX_MONTHS - 1;
    }

    CompletedMonth *month = &tracker->completed[tracker->completedCount++];
    strncpy(month->label, label, sizeof(month->label) - 1);
    month->label[sizeof(month->label) - 1] = '\0';
    month->income = tracker->income;
    month->emi = tracker->emi;
    month->budget = tracker->budget;
    month->total = total;
    month->savingsPercent = savingsPercent(tracker);
    month->withinBudget = (tracker->setupComplete && tracker->budget > 0.0 &&
                           tracker->income > 0.0 && total > 0.0 &&
                           total <= tracker->budget);

    time_t now = time(NULL);
    struct tm *local = localtime(&now);
    if (local != NULL) {
        snprintf(tracker->lastUpdateDate, sizeof(tracker->lastUpdateDate),
                 "%04d-%02d-%02d", local->tm_year + 1900,
                 local->tm_mon + 1, local->tm_mday);
    }

    printf("Month %s confirmed complete. Totals stored.\n", label);
    updateAchievements(tracker);

    for (int i = 0; i < CATEGORIES; i++) {
        tracker->expenses[i] = 0.0;
    }

    printf("Current category totals reset for the next month.\n");
    saveTracker(tracker);
}

static void showBadges(const Tracker *tracker)
{
    printf("\n========== ACHIEVEMENTS =========\n");

    for (int i = 0; i < 3; i++) {
        printf("%s: %s\n", BADGE_NAMES[i], tracker->earnedBadges[i] ? "EARNED" : "Not earned");
    }
    for (int i = 0; i < 3; i++) {
        printf("%s: %s\n", FUN_BADGE_NAMES[i], tracker->funBadges[i] ? "EARNED" : "Not earned");
    }

    int budgetStreak = consecutiveWithinBudget(tracker);
    printf("\nObjective achievement rules and progress:\n");
    printf("- First Expense: recorded data confirms one or more expense entries.\n");
    printf("- Budget Ninja: %d / 6 consecutive confirmed within-budget months.\n",
           budgetStreak > 6 ? 6 : budgetStreak);
    printf("- Financial Legend: 6 consecutive confirmed within-budget months meeting %.2f%% savings.\n",
           tracker->savingsGoalPercent);
    printf("- Expense Logger: record at least one expense (fun badge).\n");
    printf("- Steady Saver: 3 recent confirmed months meeting the savings target.\n");
    printf("- Planning Pro: save a reviewed allocation plan.\n");
    printf("- Badges are not awarded repeatedly or for unconfirmed months.\n");

    printf("\nCompleted confirmed months recorded: %d\n", tracker->completedCount);
    for (int i = 0; i < tracker->completedCount; i++) {
        const CompletedMonth *month = &tracker->completed[i];
        printf("%s: confirmed, saved %.2f%%, %s budget\n",
               month->label, month->savingsPercent,
               month->withinBudget ? "within" : "over");
    }
}
static void showMenu(void)
{
    printf("\n=====================================\n");
    printf("      MONTHLY EXPENSE TRACKER\n");
    printf("=====================================\n");
    printf("1. Set up or edit income, EMI, savings, and budget\n");
    printf("2. Add expense\n");
    printf("3. View summary, analysis, and recommendations\n");
    printf("4. Review and complete this month\n");
    printf("5. View achievements and progress\n");
    printf("6. View savings projections\n");
    printf("7. View six-month local leaderboard\n");
    printf("8. Manage optional savings goal\n");
    printf("9. Set monthly update reminder\n");
    printf("10. Save summary/recommendations report\n");
    printf("11. Exit\n");
}

static void showSavingsProjections(const Tracker *tracker)
{
    printf("\n========== SAVINGS PROJECTION =========\n");
    if (tracker->income <= 0.0) {
        printf("Not enough data: enter monthly income, EMI, expenses, and a savings target first.\n");
        return;
    }

    double afterEmi = tracker->income - tracker->emi;
    if (afterEmi < 0.0) afterEmi = 0.0;
    double recordedSavings = afterEmi - totalExpenses(tracker);
    if (recordedSavings < 0.0) recordedSavings = 0.0;
    double target = tracker->plannedSavings;
    if (target <= 0.0) target = afterEmi * tracker->savingsGoalPercent / 100.0;

    double high = target > recordedSavings ? target : recordedSavings;
    if (high <= 0.0) high = afterEmi * 0.20;
    double moderate = high * 0.70;
    double spending = high * 0.40;

    printf("Assumptions: income and EMI stay constant; monthly expense and savings data are estimates.\n");
    printf("Income Rs. %.2f, EMI Rs. %.2f, recorded/estimated savings Rs. %.2f.\n",
           tracker->income, tracker->emi, recordedSavings);
    printf("These estimates are not guaranteed results.\n\n");
    printf("%-18s %-24s %-14s %s\n", "Scenario", "Monthly savings estimate", "6 months", "1 year");
    printf("%-18s Rs. %-20.2f Rs. %-10.2f Rs. %.2f\n", "High Saving", high, high * 6.0, high * 12.0);
    printf("%-18s Rs. %-20.2f Rs. %-10.2f Rs. %.2f\n", "Moderate Saving", moderate, moderate * 6.0, moderate * 12.0);
    printf("%-18s Rs. %-20.2f Rs. %-10.2f Rs. %.2f\n", "High Spending", spending, spending * 6.0, spending * 12.0);
}

static void showSixMonthLeaderboard(const Tracker *tracker)
{
    typedef struct { const char *name; int withinBudget; int badges; } Leader;
    Leader local = {"This local user", 0, 0};

    for (int i = tracker->completedCount - 1, count = 0; i >= 0 && count < 6; i--, count++) {
        if (tracker->completed[i].withinBudget) local.withinBudget++;
    }
    for (int i = 0; i < 3; i++) {
        if (tracker->earnedBadges[i]) local.badges++;
        if (tracker->funBadges[i]) local.badges++;
    }

    Leader all[6] = {
        {"Sample: Maya", 5, 4}, {"Sample: Rahul", 4, 5},
        {"Sample: Noor", 3, 3}, {"Sample: Alex", 2, 2},
        {"Sample: Dev", 1, 1}, local
    };

    for (int i = 0; i < 6; i++) {
        for (int j = i + 1; j < 6; j++) {
            if (all[j].withinBudget > all[i].withinBudget ||
                (all[j].withinBudget == all[i].withinBudget && all[j].badges > all[i].badges)) {
                Leader temp = all[i]; all[i] = all[j]; all[j] = temp;
            }
        }
    }

    printf("\n========== SIX-MONTH LOCAL LEADERBOARD =========\n");
    printf("Local demonstration data only; these are not live or real shared users.\n");
    printf("Ranking: months within budget first, then badge count.\n");
    for (int i = 0; i < 6; i++) {
        printf("%d. %-16s | within budget: %d/6 | badges: %d\n",
               i + 1, all[i].name, all[i].withinBudget, all[i].badges);
    }
    if (tracker->completedCount == 0) {
        printf("The local user's row has no confirmed monthly records yet.\n");
    }
}

static void manageSavingsGoal(Tracker *tracker)
{
    printf("\n========== SAVINGS GOAL =========\n");
    if (tracker->savingsGoal.name[0] != '\0') {
        printf("Current goal: %s\nTarget: Rs. %.2f\nDate: %s\n",
               tracker->savingsGoal.name, tracker->savingsGoal.target,
               tracker->savingsGoal.targetDate[0] ? tracker->savingsGoal.targetDate : "Not set");
        double saved = tracker->income - tracker->emi - totalExpenses(tracker);
        if (saved < 0.0) saved = 0.0;
        double progress = tracker->savingsGoal.target > 0.0 ? saved * 100.0 / tracker->savingsGoal.target : 0.0;
        printf("Recorded estimated savings: Rs. %.2f (%.1f%% of target).\n", saved, progress);
        if (progress >= 100.0) printf("The recorded estimate indicates the target has been reached.\n");
        else printf("Progress is based on current recorded data and may change.\n");
    } else {
        printf("No savings goal is set.\n");
    }

    char answer[20];
    int choice = -1;
    for (;;) {
        int status = readLine("1=edit, 2=remove, 0=back: ", answer, sizeof(answer));
        if (status < 0) return;
        if (status == 0) continue;
        if (strcmp(answer, "0") == 0) { choice = 0; break; }
        if (strcmp(answer, "1") == 0) { choice = 1; break; }
        if (strcmp(answer, "2") == 0) { choice = 2; break; }
        printf("Invalid choice. Enter 0, 1, or 2.\n");
    }
    if (choice == 0) return;
    if (choice == 2) {
        memset(&tracker->savingsGoal, 0, sizeof(tracker->savingsGoal));
        saveTracker(tracker);
        printf("Savings goal removed.\n");
        return;
    }

    if (!readLine("Enter goal name: ", tracker->savingsGoal.name, sizeof(tracker->savingsGoal.name))) return;
    if (!readDoubleRange("Enter target amount (Rs): ", 1.0, MAX_MONEY, 0, &tracker->savingsGoal.target)) return;

    tracker->savingsGoal.targetDate[0] = '\0';
    for (;;) {
        int status = readOptionalLine("Enter target date (YYYY-MM, or blank): ",
                                      tracker->savingsGoal.targetDate,
                                      sizeof(tracker->savingsGoal.targetDate));
        if (status < 0) return;
        if (status == 0) continue;
        if (tracker->savingsGoal.targetDate[0] == '\0') break;
        if (validMonthLabel(tracker->savingsGoal.targetDate)) break;
        printf("Invalid target date. Use YYYY-MM with a month from 01 to 12, or leave blank.\n");
        tracker->savingsGoal.targetDate[0] = '\0';
    }
    saveTracker(tracker);
    printf("Savings goal updated successfully.\n");
}

static void setReminder(Tracker *tracker)
{
    printf("\n========== MONTHLY REMINDER =========\n");
    printf("This terminal program shows an in-app reminder only while it is open.\n");
    printf("It cannot send background notifications when closed.\n");

    int enabled;
    if (!readIntRange("Enable in-app monthly reminder? (1=yes, 0=no): ", 0, 1, 0, &enabled)) return;
    tracker->reminderEnabled = enabled;
    if (enabled) {
        if (!readIntRange("Reminder day of month (1-28): ", 1, 28, 0, &tracker->reminderDay)) return;
    }
    saveTracker(tracker);
    printf("Reminder preference saved.\n");
}

static void checkReminder(const Tracker *tracker)
{
    if (!tracker->reminderEnabled) return;
    time_t now = time(NULL);
    struct tm *local = localtime(&now);
    if (local == NULL) return;
    if (local->tm_mday >= tracker->reminderDay) {
        char monthYear[MAX_NAME];
        snprintf(monthYear, sizeof(monthYear), "%04d-%02d", local->tm_year + 1900, local->tm_mon + 1);
        if (tracker->lastUpdateDate[0] == '\0' || strncmp(tracker->lastUpdateDate, monthYear, 7) != 0) {
            printf("REMINDER: It may be time to update this month's expenses.\n");
        }
    }
}

static void saveSummaryReport(const Tracker *tracker)
{
    FILE *file = fopen(REPORT_FILE, "w");
    if (file == NULL) {
        printf("ERROR: Could not open '%s': %s\n", REPORT_FILE, strerror(errno));
        return;
    }

    fprintf(file, "MONTHLY EXPENSE SUMMARY AND RECOMMENDATIONS\n");
    fprintf(file, "Saving replaces the previous report in this file.\n\n");
    for (int i = 0; i < CATEGORIES; i++)
        fprintf(file, "%s: Rs. %.2f\n", CATEGORY_NAMES[i], tracker->expenses[i]);
    fprintf(file, "Income: Rs. %.2f\nEMI: Rs. %.2f\nBudget: Rs. %.2f\n",
            tracker->income, tracker->emi, tracker->budget);
    fprintf(file, "Total expenses: Rs. %.2f\nEstimated savings: Rs. %.2f\nSavings percentage: %.2f%% of disposable income after EMI\n",
            totalExpenses(tracker), savingsAmount(tracker), savingsPercent(tracker));

    fprintf(file, "\nRecommendations:\n");
    if (totalExpenses(tracker) == 0.0) {
        fprintf(file, "- No expenses are recorded yet. Add expenses to receive useful observations.\n");
    } else {
        if (tracker->budget > 0.0 && totalExpenses(tracker) > tracker->budget)
            fprintf(file, "- Spending is over budget. Review optional planned purchases.\n");
        else if (tracker->budget > 0.0 && totalExpenses(tracker) >= tracker->budget * 0.80)
            fprintf(file, "- Spending is close to the budget. Plan remaining needs before optional purchases.\n");
        else
            fprintf(file, "- Spending is within the recorded budget limit.\n");

        if (tracker->income > 0.0)
            fprintf(file, "- Estimated savings are Rs. %.2f (%.2f%% of income).\n",
                    tracker->income - totalExpenses(tracker), savingsPercent(tracker));
    }

    fprintf(file, "Recommendations are educational and are not financial-product advice.\n");

    if (ferror(file)) printf("ERROR: Writing '%s' failed.\n", REPORT_FILE);
    else if (fclose(file) != 0) printf("ERROR: Could not close '%s'.\n", REPORT_FILE);
    else printf("Summary report replaced and saved successfully to '%s'.\n", REPORT_FILE);
}

static int parseSavedDouble(const char *text, double minimum, double maximum, double *value)
{
    char *end;
    errno = 0;
    double number = strtod(text, &end);
    if (errno != 0 || end == text || *end != '\0' || !isfinite(number) ||
        number < minimum || number > maximum) {
        return 0;
    }
    *value = number;
    return 1;
}

int main(void)
{
    Tracker tracker;
    loadTracker(&tracker);
    checkReminder(&tracker);

    int choice;
    do {
        showMenu();
        int inputStatus = readIntRange("Enter your choice (1-11): ", 1, 11, 0, &choice);
        if (inputStatus < 0) {
            choice = 11;
            break;
        }

        switch (choice) {
        case 1: setupTracker(&tracker); break;
        case 2: addExpense(&tracker); break;
        case 3: showAnalysisAndRecommendations(&tracker); break;
        case 4: completeMonth(&tracker); break;
        case 5: showBadges(&tracker); break;
        case 6: showSavingsProjections(&tracker); break;
        case 7: showSixMonthLeaderboard(&tracker); break;
        case 8: manageSavingsGoal(&tracker); break;
        case 9: setReminder(&tracker); break;
        case 10: saveSummaryReport(&tracker); break;
        case 11: printf("\nThank you for using the Expense Tracker!\n"); break;
        }

        updateAchievements(&tracker);
    } while (choice != 11);

    return 0;
}